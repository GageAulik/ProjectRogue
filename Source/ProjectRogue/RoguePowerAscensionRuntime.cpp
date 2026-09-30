#include "RoguePowerAscensionRuntime.h"
#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "RogueDamage.h"
#include "RogueVFX.h"
#include "RogueAscensionArt.h"

namespace
{
FVector ClearEndpoint(const UObject* Context,const FVector& From,const FVector& Wanted,float Radius=4.f)
{
    const FVector Direction=(Wanted-From).GetSafeNormal2D();
    const float Distance=FVector::Dist2D(From,Wanted);
    if(Direction.IsNearlyZero())return From;
    const float Clear=ARogueHero::GetClearMeleeReach(Context,From,Direction,Distance+Radius,Radius)-Radius;
    return From+Direction*FMath::Clamp(Clear,0.f,Distance);
}
TArray<ARogueEnemy*> OrderedTargets(ARogueGameMode* Mode,FVector Center,float Range)
{
    TArray<ARogueEnemy*> Result;
    for(ARogueEnemy* E:Mode->Enemies)
        if(IsValid(E)&&!E->bDead&&FVector::DistSquared2D(Center,E->GetActorLocation())<=FMath::Square(Range+E->CollisionRadius)&&
            ARogueHero::HasClearMeleePath(Mode,Center,E->GetActorLocation(),4.f))Result.AddUnique(E);
    Result.StableSort([&](const ARogueEnemy& A,const ARogueEnemy& B){return FVector::DistSquared2D(Center,A.GetActorLocation())<FVector::DistSquared2D(Center,B.GetActorLocation());});
    return Result;
}
}

bool FRoguePowerAscensionRuntime::Begin(URogueDivinity* D,FName Id,FVector Origin,FVector End,float Radius,float Damage,float Slow,float Bleed,bool bHex,ARogueEnemy* Target,bool bAlreadyScaled)
{
    if(!D||!D->Mode||!D->Mode->Hero||D->Mode->Phase!=ERoguePhase::Playing||bResolving||D->bEvolutionSecondary)return false;
    const int32 Branch=D->GetAscensionBranch(Id);if(!Branch)return false;
    // These families own physical actors and preserve their source-specific AI.
    if(Id==TEXT("MoonScythe")||Id==TEXT("AsphodelLegion")||Id==TEXT("ShadesOfStyx")||Id==TEXT("OssuaryArchers")||Id==TEXT("GraveCaptain")||Id==TEXT("SoulHarvest")||Id==TEXT("AlphaPack"))return false;
    FCast C;C.Id=Id;C.Branch=Branch;C.Origin=Origin;C.End=End;C.HeroStart=D->Mode->Hero->GetActorLocation();
    const float Area=bAlreadyScaled?1.f:D->Mode->Hero->Stats.AreaMultiplier*D->GetPowerAreaMultiplier(Id);
    C.Radius=FMath::Max(1.f,Radius*Area);C.Damage=FMath::Max(0.f,Damage*(bAlreadyScaled?1.f:D->GetPowerDamageMultiplier(Id)));
    C.Slow=Slow;C.Bleed=Bleed*(bAlreadyScaled?1.f:D->GetPowerDamageMultiplier(Id));C.bHex=bHex;
    C.StatusDPS=(2.f+2.f*D->GetValue(Id))*D->DamageScale()*D->GetPowerDamageMultiplier(Id);
    if(Id==TEXT("IonSparks"))C.SourceTarget=D->Mode->FindNearestEnemy(Origin,24.f);
    if(Id==TEXT("SearingBrand"))
    {C.StatusDPS=(3.f+2.f*D->GetValue(Id))*D->DamageScale()*D->GetPowerDamageMultiplier(Id);C.StatusDuration=D->HasEvolution(Id,TEXT("LingeringBrand"))?5.f:3.f;}
    Build(D,C,Target);
    if(C.Parts.IsEmpty())return false;
    if(Id==TEXT("Retaliation")&&D->HasEvolution(Id,TEXT("Resolve")))D->EvolutionGuardRemaining=FMath::Max(D->EvolutionGuardRemaining,1.5f);
    if(Id==TEXT("FuneralRites")&&D->HasEvolution(Id,TEXT("Communion")))D->Mode->Hero->TryRestoreLife(.1f,TEXT("Power.FuneralRites.Communion"),8.f);
    if(Id==TEXT("StaticField")&&D->HasEvolution(Id,TEXT("Echo")))
    {
        for(int32 Pulse=0;Pulse<3;++Pulse)
            if(++D->EvolutionCastCounts.FindOrAdd(Id)%3==0)
            {if(Branch==1)C.NamedEchoGroups.Add(Pulse);else for(int32 Part=0;Part<4;++Part)C.NamedEchoGroups.Add(Pulse*4+Part);}
    }
    for(FPart& P:C.Parts)
    {
        P.Key=FName(*FString::Printf(TEXT("Ascension.%u"),++Sequence));P.Position=P.From;
        C.Duration=FMath::Max(C.Duration,P.Start+P.Duration);
    }
    Casts.Add(MoveTemp(C));++CommittedCastCount;return true;
}

void FRoguePowerAscensionRuntime::Build(URogueDivinity* D,FCast& C,ARogueEnemy* Target)
{
    auto* M=D->Mode.Get();const FName Id=C.Id;const bool A=C.Branch==1;
    FVector Aim=(C.End-C.Origin).GetSafeNormal2D();if(Aim.IsNearlyZero())Aim=M->Hero->GetAimDirection().GetSafeNormal2D();if(Aim.IsNearlyZero())Aim=FVector::ForwardVector;
    const FVector Side(-Aim.Y,Aim.X,0.f);const float R=C.Radius;
    const float Speed=1.f+D->GetPowerUpgradeValue(Id,TEXT("Speed"));
    const float Area=M->Hero->Stats.AreaMultiplier*D->GetPowerAreaMultiplier(Id);
    const auto Has=[&](const TCHAR* Key){return D->HasEvolution(Id,Key);};
    const float TargetRange=Id==TEXT("DivineReprisal")&&Has(TEXT("Crossfire"))?700.f:FMath::Max(600.f*Area,R*1.8f);
    auto Candidates=OrderedTargets(M,C.Origin,TargetRange);
    auto Point=[&](int32 Index,float Distance)->FVector{return Candidates.IsValidIndex(Index)?Candidates[Index]->GetActorLocation():C.Origin+Aim.RotateAngleAxis(Index*47.f,FVector::UpVector)*Distance;};
    auto Add=[&](EPath Path,FName Form,FVector From,FVector To,float Start,float Duration,float Width,float Factor,int32 Group)->FPart&
    {FPart& P=C.Parts.AddDefaulted_GetRef();P.Path=Path;P.Form=Form;P.From=P.Anchor=From;P.To=ClearEndpoint(D->Mode.Get(),From,To);P.Start=Start;P.Duration=FMath::Max(.03f,Duration);P.Radius=FMath::Max(2.f,Width);P.DamageScale=Factor;P.Group=Group;return P;};
    auto Disc=[&](FName Form,FVector At,float Delay,float Width,float Factor,int32 Group)->FPart&
    {return Add(EPath::Point,Form,At,At,Delay,.22f,Width,Factor,Group);};
    auto Ring=[&](FName Form,FVector At,float Delay,float Duration,float Reach,float Factor,int32 Group,bool Inward=false)->FPart&
    {FPart& P=Add(Inward?EPath::ContractingRing:EPath::ExpandingRing,Form,At,At,Delay,Duration,26.f*Area,Factor,Group);P.Arc=Reach;return P;};
    if(Id==TEXT("Thunderbolt")||Id==TEXT("IonSparks"))
    {
        const bool Ion=Id==TEXT("IonSparks");
        if(C.SourceTarget.IsValid())Candidates.Remove(C.SourceTarget.Get());
        if(Target){Candidates.Remove(Target);Candidates.Insert(Target,0);}
        if(A)
        {
            const int32 Count=FMath::Min(Candidates.Num(),(Ion?8:12)+(Ion?(Has(TEXT("Fork"))?1:0):D->GetRank(TEXT("Stormchain"))));FVector Previous=C.Origin;
            for(int32 I=0;I<Count;++I)
            {const float Retention=Ion?1.f:FMath::Min(.95f,.8f+.05f*D->QualityMultiplier(D->GetRarity(TEXT("Stormchain"))))/.85f;const FVector At=Candidates[I]->GetActorLocation();auto& P=Add(EPath::Beam,NAME_None,Previous,At,I*.075f/Speed,.12f/Speed,14.f*Area,I?(Ion&&I>=8?.5f:.65f*Retention):1.f,0);P.bLink=true;Previous=At;}
        }
        else if(Ion)
        {
            const int32 Count=FMath::Min(6+(Has(TEXT("Fork"))?1:0),Candidates.Num());
            for(int32 I=0;I<Count;++I)
            {const float Factor=I>=6?.5f:1.f;const FVector From=I?Candidates[I-1]->GetActorLocation():C.Origin,To=Candidates[I]->GetActorLocation();auto& Link=Add(EPath::Beam,NAME_None,From,To,.12f,.55f,11.f*Area,.6f*Factor,0);Link.bLink=true;auto& Surge=Add(EPath::Line,NAME_None,From,To,.72f,.22f/Speed,30.f*Area,.8f*Factor,1);Surge.bLink=true;}
        }
        else
        {
            const FVector Cloud=Target?Target->GetActorLocation():C.End;
            const int32 Bolts=6+D->GetRank(TEXT("Stormchain"));
            FVector Previous=Cloud;TWeakObjectPtr<ARogueEnemy> PreviousTarget;
            for(int32 I=0;I<Bolts;++I)
            {
                const float Retention=I>=6?FMath::Min(.95f,.8f+.05f*D->QualityMultiplier(D->GetRarity(TEXT("Stormchain"))))/.85f:1.f;
                const FVector At=Point(I,150.f*Area);auto& Bolt=Add(EPath::Line,NAME_None,Previous,At,.18f+I*.25f,.10f,38.f*Area,.35f*Retention,I);
                Bolt.Height=170.f;Bolt.ExcludedTarget=PreviousTarget;Previous=At;
                PreviousTarget=Candidates.IsValidIndex(I)?Candidates[I]:nullptr;
            }
            Disc(NAME_None,Cloud,.4f+Bolts*.25f,150.f*Area,.65f,Bolts+1);
        }
        if(Ion)for(auto& Part:C.Parts)Part.ExcludedTarget=C.SourceTarget;
        if(!Ion&&Has(TEXT("Conduction"))&&Target&&Target->GetStatusRemaining(ERogueStatusEffect::Electrified)>0.f)
        {auto Neighbors=OrderedTargets(M,Target->GetActorLocation(),140.f);Neighbors.Remove(Target);for(int32 I=0;I<FMath::Min(3,Neighbors.Num());++I){auto& Arc=Add(EPath::Beam,NAME_None,Target->GetActorLocation(),Neighbors[I]->GetActorLocation(),.12f,.2f,14.f*Area,.4f,100);Arc.bLink=Arc.bSecondary=true;}}
    }
    else if(Id==TEXT("StaticField"))
    {
        if(A)
        {
            for(int32 Beat=0;Beat<3;++Beat)for(int32 I=0;I<3;++I)
            {const FVector Center=ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Aim*(90.f+Beat*100.f)*Speed);const FVector V=FVector(R*.65f,0,0).RotateAngleAxis(I*120.f+Beat*40.f,FVector::UpVector);const FVector W=V.RotateAngleAxis(120.f,FVector::UpVector);auto& P=Add(EPath::Beam,NAME_None,Center+V,Center+W,Beat*.9f,.75f,25.f*Area,1.15f,Beat);P.Anchor=Center;P.bLink=true;P.Angle=70.f;}
        }
        else
        {
            for(int32 Beat=0;Beat<3;++Beat)
            {const FVector At=Point(Beat,200.f+Beat*80.f);auto& Core=Add(EPath::Tracking,NAME_None,Beat?Point(Beat-1,200.f):C.Origin,At,Beat*.9f,.85f/Speed,48.f*Area,.65f,Beat*4);if(Candidates.IsValidIndex(Beat))Core.Target=Candidates[Beat];
                for(int32 I=0;I<3;++I)Add(EPath::Arc,NAME_None,At,Point(Beat+I+1,R),Beat*.9f+.6f,.35f/Speed,20.f*Area,.2f,Beat*4+I+1).Arc=(I-1)*70.f;
            }Disc(NAME_None,Point(2,360.f),2.75f,R,.6f,14);
        }
    }
    else if(Id==TEXT("BloodNova"))
    {
        if(A)for(int32 I=0;I<6;++I){auto& P=Add(EPath::Spiral,NAME_None,C.Origin,C.Origin,0.f,.95f,38.f*Area,1.25f,0);P.Angle=I*60.f;P.Arc=R*1.3f;}
        else
        {
            Candidates.StableSort([](const ARogueEnemy& X,const ARogueEnemy& Y){return X.IsBleeding()&&!Y.IsBleeding();});
            for(int32 I=0;I<8;++I){const FVector Out=Aim.RotateAngleAxis(I*45.f,FVector::UpVector);const FVector At=C.Origin+Out*60.f;auto& P=Add(EPath::Line,NAME_None,At,Point(I,R*1.4f),.22f,.55f,30.f*Area,1.35f,0);P.Height=28.f;}
        }
    }
    else if(Id==TEXT("FrostNova"))
    {
        if(A)for(int32 I=0;I<8;++I){const FVector End=C.Origin+Aim.RotateAngleAxis(I*45.f,FVector::UpVector)*R;Add(EPath::Line,TEXT("IcePillar"),C.Origin,End,.12f,.6f,28.f*Area,1.f,0);Disc(TEXT("IcePillar"),ClearEndpoint(D->Mode.Get(),C.Origin,End),.76f,75.f*Area,.45f,1);}
        else{Ring(TEXT("IcePillar"),C.Origin,0.f,.5f,R,.7f,0);for(int32 I=0;I<8;++I)Disc(TEXT("IcePillar"),Point(I,R*.8f),.58f+I*.04f,85.f*Area,.75f,1);}
    }
    else if(Id==TEXT("TidalWave")||Id==TEXT("Riptide"))
    {
        const bool Lance=Id==TEXT("Riptide");const FVector End=C.End.Equals(C.Origin)?C.Origin+Aim*500.f*Area:C.End;
        const float Duration=FMath::Max(.25f,float(FVector::Dist2D(C.Origin,End))/(Lance?700.f:500.f)/Speed);
        if(A)
        {for(int32 I=-1;I<=1;++I){const FVector From=C.Origin+Side*I*(Lance?18.f:R*.7f);auto& P=Add(EPath::Arc,Lance?TEXT("WaterSerpent"):TEXT("SeaHorse"),From,End+Side*I*(Lance?0.f:R*.7f),0.f,Duration,Lance?22.f*Area:R*.45f,1.f,0);P.Arc=I*(Lance?120.f:30.f)*Area;}Disc(NAME_None,End,Duration,.6f*R+(Lance?70.f*Area:0.f),.4f,1);}
        else if(Lance)
        {auto& P=Add(EPath::Arc,TEXT("WaterSerpent"),C.Origin,End,0.f,Duration,45.f*Area,.8f,0);P.Arc=135.f*Area;Disc(TEXT("WaterSerpent"),End,Duration,.8f*R+70.f*Area,.7f,1);}
        else
        {Add(EPath::Line,NAME_None,C.Origin,End,0.f,Duration,R*.7f,.75f,0);auto& P=Add(EPath::Arc,NAME_None,End,End+Aim*120.f*Area,Duration,.6f,R*.8f,.75f,1);P.Height=130.f;}
    }
    else if(Id==TEXT("Undertow"))
    {
        if(A)for(int32 I=0;I<3;++I){auto& P=Ring(NAME_None,C.Origin,I*.35f,.55f,R,.45f,I);P.bFollowHero=true;}
        else{for(int32 I=0;I<6;++I)Disc(TEXT("WaterSerpent"),Point(I,R*.65f),.18f+I*.045f,80.f*Area,.75f,0);Ring(NAME_None,C.Origin,.55f,.45f,R,.6f,1);}
    }
    else if(Id==TEXT("Retaliation"))
    {
        if(A){auto& P=Add(EPath::Beam,TEXT("SpectralGuardian"),C.Origin-Side*R*.7f,C.Origin+Side*R*.7f,0.f,.25f,60.f*Area,.65f,0);P.Height=25.f;Add(EPath::Line,TEXT("SpectralGuardian"),C.Origin,C.Origin+Aim*R*1.5f,.25f,.35f,60.f*Area,.85f,1);}
        else for(int32 I=0;I<7;++I){const FVector Direction=Aim.RotateAngleAxis((I-3)*25.f,FVector::UpVector);Add(EPath::Line,TEXT("SpectralGuardian"),C.Origin+Direction*25.f,C.Origin+Direction*R*1.3f,I*.045f,.3f,28.f*Area,1.4f,0);}
    }
    else if(Id==TEXT("SacredGround"))
    {
        // Every emission divides its own declared share across targets. Twelve
        // visible pillars do not each receive the original entire sanctuary budget.
        if(A)for(int32 Beat=0;Beat<3;++Beat)for(int32 I=0;I<4;++I)
        {auto& P=Add(EPath::Orbit,TEXT("SpectralGuardian"),C.Origin,C.Origin,Beat*.55f,.5f,70.f*Area,.125f,Beat*4+I);P.Angle=I*90.f+Beat*30.f;P.Arc=R*.55f;P.bFollowHero=P.bSharedBudget=true;}
        else for(int32 Beat=0;Beat<3;++Beat)for(int32 I=0;I<4;++I)
        {auto& P=Disc(TEXT("SpectralGuardian"),C.Origin+Aim.RotateAngleAxis(I*90.f,FVector::UpVector)*R*.6f,.18f+Beat*.5f,75.f*Area,.125f,Beat*4+I);P.bSharedBudget=true;P.Height=35.f;}
    }
    else if(Id==TEXT("DivineReprisal"))
    {
        for(int32 I=0;I<2;++I)
        {const FVector Start=C.Origin+Side*(I?50.f:-50.f);
            const FVector End=!A&&!Candidates.IsEmpty()?Point(Has(TEXT("Crossfire"))?I:0,450.f*Area):(Has(TEXT("Crossfire"))?Point(I,450.f*Area):C.End+Side*(I?50.f:-50.f));
            if(A){auto& Guard=Add(EPath::Orbit,TEXT("SpectralGuardian"),C.Origin,C.Origin,0.f,.45f,22.f*Area,0.f,I);Guard.bHarmless=true;Guard.Angle=I*180.f;Guard.Arc=65.f*Area;Add(EPath::Line,TEXT("SpectralGuardian"),Start,End,.45f,.55f/Speed,26.f*Area,1.25f,I);}
            else{Add(EPath::Line,NAME_None,Start,End,0.f,.45f/Speed,25.f*Area,.65f,I);auto& P=Add(EPath::Beam,NAME_None,End-Side*100.f*Area,End+Side*100.f*Area,.6f,.3f,25.f*Area,.75f,2+I);P.bLink=true;}
        }
    }
    else if(Id==TEXT("FuneralRites"))
    {
        if(A)for(int32 I=0;I<3;++I){auto& P=Ring(TEXT("SpectralReaper"),C.Origin,I*.4f,.55f,R*(1.f+.2f*I),.55f,I);P.Height=20.f;}
        else{const FVector End=Point(0,R*1.6f);Add(EPath::Line,TEXT("SpectralReaper"),C.Origin,End,0.f,.8f,55.f*Area,.65f,0);Disc(TEXT("SpectralReaper"),End,.8f,R,.9f,1);}
    }
    else if(Id==TEXT("Thornlash"))
    {
        const int32 Count=FMath::Min(D->GetThornlashRayCount(),Candidates.Num());FVector Previous=C.Origin;
        for(int32 I=0;I<Count;++I)
        {
            const FVector End=Candidates[I]->GetActorLocation();auto& P=Add(EPath::Beam,TEXT("HydraVine"),A?C.Origin:Previous,End,I*(A?.015f:.12f),.3f/Speed,24.f*Area,A?1.2f:.75f,0);P.bLink=true;P.Target=Candidates[I];P.bFollowHero=A||I==0;if(!A&&I)P.SourceTarget=Candidates[I-1];
            if(!A){auto& Cut=Add(EPath::Beam,TEXT("HydraVine"),Previous,End,.65f,.28f/Speed,32.f*Area,.65f,1);Cut.bLink=true;Cut.Target=Candidates[I];Cut.bFollowHero=I==0;if(I)Cut.SourceTarget=Candidates[I-1];}
            if(Has(TEXT("Branching")))
            {
                auto Neighbors=OrderedTargets(M,End,100.f+12.f*Area);int32 Used=0;
                for(auto* E:Neighbors)if(Candidates.IndexOfByKey(E)>=Count||!Candidates.Contains(E))
                {const float Delay=FMath::Max(.32f+I*.015f,(A?0.f:(Count-1)*.12f)+.3f/Speed);auto& B=Add(EPath::Beam,TEXT("HydraVine"),End,E->GetActorLocation(),Delay,.2f/Speed,12.f*Area,.4f,0);B.bLink=true;B.bCanEcho=false;B.Target=E;B.SourceTarget=Candidates[I];if(++Used==2)break;}
            }
            Previous=End;
        }
    }
    else if(Id==TEXT("BirdSwarm"))
    {
        const int32 Count=A?8:3;
        for(int32 I=0;I<Count;++I)
        {const FVector Out=Aim.RotateAngleAxis(I*360.f/Count,FVector::UpVector),From=C.Origin+Out*R*.65f,Focus=Point(I,R*1.7f);
            FVector FlightDirection=(Focus-From).GetSafeNormal2D();if(FlightDirection.IsNearlyZero())FlightDirection=Out;
            const FVector End=ClearEndpoint(M,From,A?Focus+FlightDirection*R*.85f:Focus);
            auto& P=Add(A?EPath::Line:EPath::Arc,TEXT("SpiritBird"),From,End,I*.025f,.4f, A?24.f*Area:60.f*Area,A?1.2f:1.4f,0);P.Arc=A?0.f:(I-1)*R*.75f;P.Height=20.f;
            auto& Back=Add(EPath::Arc,TEXT("SpiritBird"),End,From,.45f+I*.025f,.3f,22.f*Area,0.f,1);Back.bReturn=Back.bHarmless=true;Back.Arc=40.f;Back.Height=20.f;}
    }
    else if(Id==TEXT("StoneWard"))
    {
        C.bFinish=false;
        if(A){const int32 Count=FMath::Max(1,D->GetStoneWardCount());for(int32 I=0;I<Count;++I)Add(EPath::Line,TEXT("Boulder"),C.Origin,Point(I,500.f*Area),I*.05f,1.15f/Speed,48.f*Area,.6f,I);}
        else{auto& P=Ring(TEXT("Boulder"),C.Origin,0.f,.45f,R*1.65f,.35f,0);P.Angle=25.f;}
    }
    else if(Id==TEXT("EmberFan")||Id==TEXT("SearingBrand"))
    {
        const bool Brand=Id==TEXT("SearingBrand");FVector End=Brand?C.End:C.Origin+Aim*R*1.4f;
        if(!Brand&&!A)
        {
            ARogueEnemy* Landing=nullptr;float Best=MAX_flt;
            for(auto* Enemy:Candidates)
            {
                const FVector Delta=Enemy->GetActorLocation()-C.Origin;
                if(FVector::DotProduct(Delta,Aim)<=0.f||Delta.SizeSquared2D()>FMath::Square(R*1.4f))continue;
                const float Distance=FVector::DistSquared2D(Enemy->GetActorLocation(),End);
                if(Distance<Best){Best=Distance;Landing=Enemy;}
            }
            if(Landing)End=Landing->GetActorLocation();
        }
        if(A)
        {for(int32 I=0;I<6;++I){const FVector To=Brand?End: C.Origin+Aim.RotateAngleAxis(-25.f+I*10.f,FVector::UpVector)*R*1.4f;auto& P=Add(EPath::Beam,TEXT("TyphonDragon"),C.Origin,To,I*.16f/Speed,.18f/Speed,38.f*Area,.25f,I);P.bLink=true;}}
        else
        {if(Brand)Disc(TEXT("Phoenix"),End,0.f,40.f*Area,.25f,0);auto& P=Add(EPath::Arc,TEXT("Phoenix"),C.Origin,End,Brand?.2f:0.f,.65f/Speed,45.f*Area,.6f,0);P.Height=120.f;P.Arc=65.f;Disc(TEXT("Phoenix"),End,(Brand?.2f:0.f)+.65f/Speed,100.f*Area,.85f,1);}
        if(Brand&&Has(TEXT("Flashover"))&&Target&&Target->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f)
        {auto& P=Disc(TEXT("Phoenix"),End,1.1f,90.f*Area,.35f,8);P.bSecondary=true;}
    }
    else if(Id==TEXT("CinderTrail"))
    {
        C.bFinish=false;
        if(A)
        {const int32 Count=D->CinderPatches.Num();if(Count==1)Disc(TEXT("Phoenix"),D->CinderPatches[0].Origin,0.f,R,.5f,0);for(int32 I=1;I<Count;++I){auto& P=Add(EPath::Line,TEXT("Phoenix"),D->CinderPatches[I-1].Origin,D->CinderPatches[I].Origin,I*.015f,.18f,R*.65f,.5f,0);P.Height=5.f;}}
        else for(int32 I=0;I<FMath::Min(4,Candidates.Num());++I)
        {const FVector Start=D->CinderPatches.IsEmpty()?C.Origin:D->CinderPatches[I%D->CinderPatches.Num()].Origin;auto& P=Add(EPath::Tracking,TEXT("Phoenix"),Start,Point(I,R*3.f),I*.05f,.7f,24.f*Area,.5f,0);P.Target=Candidates[I];}
    }
    else if(Id==TEXT("FaultLine"))
    {
        if(A)
        {for(int32 I=0;I<6;++I)Disc(TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Aim*R*(I+1)/6.f),I*.13f/Speed,65.f*Area,1.f,0);Disc(TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Aim*R),.85f/Speed,115.f*Area,.6f,1);}
        else
        {for(int32 Beat=0;Beat<4;++Beat){auto& P=Add(EPath::Beam,NAME_None,C.Origin,C.Origin+Aim*R,Beat*.35f/Speed,.3f/Speed,45.f*Area,.35f,Beat);P.bLink=true;}Disc(TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Aim*R*.6f),1.5f/Speed,110.f*Area,.4f,5);}
    }
    else if(Id==TEXT("GraniteRing"))
    {
        if(A)for(int32 I=0;I<10;++I){const FVector End=C.Origin+Aim.RotateAngleAxis(I*36.f,FVector::UpVector)*R;Add(EPath::Line,TEXT("Boulder"),C.Origin,End,0.f,.9f/Speed,38.f*Area,1.25f,0);if(Has(TEXT("ReturnWave")))Add(EPath::Line,TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,End),C.Origin,.9f/Speed,.75f/Speed,38.f*Area,.5f,1);}
        else{Ring(TEXT("Boulder"),C.Origin,0.f,.55f/Speed,R,.5f,0);Ring(TEXT("Boulder"),C.Origin,.6f/Speed,.65f/Speed,R,.8f,1,true);Disc(TEXT("Boulder"),C.Origin,1.3f/Speed,120.f*Area,.5f,2);if(Has(TEXT("ReturnWave")))Ring(TEXT("Boulder"),C.Origin,1.55f/Speed,.5f/Speed,R,.5f,3);}
    }
    else if(Id==TEXT("PestilentBloom"))
    {
        const float Growth=1.f/(1.f+D->GetPowerUpgradeValue(Id,TEXT("GrowthSpeed")));
        if(A)
        {
            FVector Before=C.End;
            for(int32 Beat=0;Beat<8;++Beat)
            {
                const FVector Goal=Point(Beat%FMath::Max(1,Candidates.Num()),R*1.5f);
                const FVector At=ClearEndpoint(D->Mode.Get(),Before,Before+(Goal-Before).GetClampedToMaxSize2D(55.f));
                Add(EPath::Line,TEXT("BloomWalker"),Before,At,.3f+Beat*.5f,.5f,R*FMath::Clamp((Beat*.5f+.3f)/Growth,.25f,1.f),1.15f,Beat);
                Before=At;
            }
        }
        else
        {
            for(int32 I=0;I<4;++I)
            {
                const FVector At=ClearEndpoint(D->Mode.Get(),C.End,C.End+Aim.RotateAngleAxis(I*90.f,FVector::UpVector)*R*.55f);
                auto& Root=Add(EPath::Beam,TEXT("BloomWalker"),C.End,At,.1f,4.1f,12.f*Area,0.f,100);Root.bLink=Root.bHarmless=true;
                for(int32 Beat=0;Beat<8;++Beat){auto& P=Disc(TEXT("BloomWalker"),At,.3f+Beat*.5f,R*.65f*FMath::Clamp((Beat*.5f+.3f)/Growth,.25f,1.f),1.1f,Beat);P.Height=15.f;P.Duration=.5f;}
            }
        }
    }
    else if(Id==TEXT("FrozenSpikes"))
    {
        const int32 Paths=A?1:3;
        for(int32 Path=0;Path<Paths;++Path)
        {const FVector Direction=A?Aim:(Point(Path,R)-C.Origin).GetSafeNormal2D();for(int32 I=0;I<6;++I)
            {const FVector At=ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Direction*R*(I+1)/6.f);Disc(TEXT("IcePillar"),At,.12f+I*.13f,70.f*Area,A?1.f:.9f,0);if(A)Add(EPath::Line,TEXT("IcePillar"),At,At+Direction*130.f*Area,.25f+I*.13f,.3f,20.f*Area,.35f,1);}
            if(!A)Disc(TEXT("IcePillar"),ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Direction*R),1.f,100.f*Area,.55f,1);}
    }
}

void FRoguePowerAscensionRuntime::Deliver(URogueDivinity* D,FCast& C,FPart& P,FVector Before,FVector Position)
{
    if(P.bHarmless||C.Damage<=0.f||(P.bSharedBudget&&P.SharedBudgetRemaining<=KINDA_SMALL_NUMBER))return;
    auto* M=D->Mode.Get();auto& Seen=C.Hits.FindOrAdd(P.Group);TArray<ARogueEnemy*> Targets;
    for(ARogueEnemy* E:M->Enemies)
    {
        if(!IsValid(E)||E->bDead||P.ExcludedTarget==E||Seen.Contains(E)||Targets.Contains(E))continue;
        const FVector At=E->GetActorLocation();bool Touch=false;float Fraction=0.f;
        if(P.Path==EPath::Point)Touch=FVector::DistSquared2D(Position,At)<=FMath::Square(P.Radius+E->CollisionRadius);
        else if(P.Path==EPath::ExpandingRing||P.Path==EPath::ContractingRing)
        {const float Old=FVector::Dist2D(P.From,Before),New=FVector::Dist2D(P.From,Position),Distance=FVector::Dist2D(P.From,At);Touch=Distance>=FMath::Min(Old,New)-P.Radius-E->CollisionRadius&&Distance<=FMath::Max(Old,New)+P.Radius+E->CollisionRadius;}
        else Touch=ARogueProjectile::SegmentHitsCircle(Before,Position,At,P.Radius+E->CollisionRadius,Fraction);
        const FVector Contact=(P.Path==EPath::Point||P.Path==EPath::ExpandingRing||P.Path==EPath::ContractingRing)?P.From:FMath::Lerp(Before,Position,Fraction);
        if(Touch&&ARogueHero::HasClearMeleePath(M,Contact,At,4.f))Targets.Add(E);
    }
    // Moving emissions own one finite damage share for their entire lifetime.
    // A later batch of contacts can spend only the remainder of that share.
    const float Budget=P.bSharedBudget&&Targets.Num()?P.SharedBudgetRemaining/Targets.Num():1.f;
    for(ARogueEnemy* E:Targets)
    {
        if(!IsValid(E)||E->bDead||M->Phase!=ERoguePhase::Playing)break;
        Seen.Add(E);++C.DeliveredHits;++DeliveredHitCount;
        const FName Id=C.Id;const FName Source=URogueRunReport::PowerSource(Id);const FVector At=E->GetActorLocation();
        const bool Ordinary=!ARogueEnemy::IsMajorBossKind(E->Kind)&&!ARogueEnemy::IsEliteKind(E->Kind);
        const float Resistance=ARogueEnemy::IsMajorBossKind(E->Kind)?.35f:ARogueEnemy::IsEliteKind(E->Kind)?.6f:1.f;
        const auto Has=[&](const TCHAR* Key){return D->HasEvolution(Id,Key);};
        const bool WasBleeding=E->IsBleeding();if(WasBleeding&&!C.CapturedDamage.Contains(E))++C.BleedingTargets;
        const bool Chilled=E->GetSlowRemaining()>0.f||E->GetStatusRemaining(ERogueStatusEffect::Frost)>0.f;
        FRogueDamageHit Hit;Hit.SourceId=Source;Hit.Type=RogueDamage::TypeForSource(Source);Hit.Delivery=ERogueDamageDelivery::Area;
        Hit.Amount=C.Damage*P.DamageScale*Budget;Hit.BleedDPS=C.Bleed;Hit.bAllowEcho=C.bAllowEcho&&!P.bSecondary&&P.bCanEcho;
        Hit.bEchoWillFollow=Hit.bAllowEcho&&(Id==TEXT("StaticField")?C.NamedEchoGroups.Contains(P.Group):D->HasReservedPowerEcho(Id));Hit.bAllowEquipmentProcs=false;
        if(Id==TEXT("BloodNova")&&Has(TEXT("OpenWounds"))&&WasBleeding)Hit.BleedDPS*=2.f;
        if(Id==TEXT("FrostNova")&&Has(TEXT("Brittle"))&&Chilled)Hit.Amount*=1.25f;
        if(Id==TEXT("FrozenSpikes")&&Has(TEXT("Brittle"))&&Chilled)Hit.Amount*=1.25f;
        if(Id==TEXT("EmberFan")&&Has(TEXT("Flashover"))&&E->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f)Hit.Amount*=1.35f;
        if(Id==TEXT("Undertow")&&Has(TEXT("Pressure"))&&FVector::Dist2D(C.Origin,At)<=C.Radius*.5f)Hit.Amount*=1.25f;
        if(Id==TEXT("Thornlash")&&Has(TEXT("Barbs")))Hit.BleedDPS+=Hit.Amount*.2f;
        float Slow=C.Slow;
        if(Id==TEXT("StaticField"))
        {
            Hit.Status.Effect=ERogueStatusEffect::Electrified;Hit.Status.Magnitude=.15f;Hit.Status.Duration=3.f;
            const bool Outer=C.Branch==1?FVector::DistSquared2D(P.Anchor,At)>=FMath::Square(C.Radius*.5f):(P.Group<12&&P.Group%4>0);
            if(Outer&&Has(TEXT("Perimeter"))){Slow=FMath::Max(Slow,.65f);D->MarkEvolutionTarget(Source,E,3.f,.15f);}
        }
        if(Id==TEXT("EmberFan")||Id==TEXT("CinderTrail")||Id==TEXT("SearingBrand"))
        {Hit.Status.Effect=ERogueStatusEffect::Burning;Hit.Status.DPS=C.StatusDPS;Hit.Status.Duration=C.StatusDuration;}
        if(Id==TEXT("PestilentBloom"))
        {
            Hit.Status.Effect=ERogueStatusEffect::Decay;Hit.Status.DPS=C.StatusDPS;Hit.Status.Duration=3.f;
            if(Has(TEXT("Wither"))){Slow=FMath::Max(Slow,.2f);D->MarkEvolutionTarget(Source,E,1.f,.15f);}
        }
        if(Id==TEXT("FrozenSpikes"))
        {Hit.Status.Effect=ERogueStatusEffect::Frost;Hit.Status.Magnitude=FMath::Min(.6f,.25f+.05f*D->GetValue(Id));Hit.Status.Duration=2.f;}
        if(Id==TEXT("DivineReprisal")&&Has(TEXT("Binding")))
        {Hit.Status.Effect=ERogueStatusEffect::Frost;Hit.Status.Magnitude=.25f;Hit.Status.Duration=2.f;D->MarkEvolutionTarget(Source,E,2.f,.15f);}
        if(Id==TEXT("Thornlash"))Slow=FMath::Max(Slow,FMath::Min(.65f,.25f+.05f*D->GetValue(Id)));
        if(Id==TEXT("BirdSwarm")&&Has(TEXT("Hamstring"))){Slow=FMath::Max(Slow,.2f);D->MarkEvolutionTarget(Source,E,1.f,.15f);}
        if(Id==TEXT("CinderTrail")&&Has(TEXT("ClingingAsh"))){Slow=FMath::Max(Slow,.2f);D->MarkEvolutionTarget(Source,E,1.f,.15f);}
        if(Id==TEXT("CinderTrail")&&Has(TEXT("BankedHeat")))Hit.Amount*=1.f+FMath::Min(.5f,D->CinderExposure.FindRef(E)*.1f);
        if(Id==TEXT("FaultLine")&&Has(TEXT("Fracture"))){E->ApplyHex(2.f,0.f);D->MarkEvolutionTarget(Source,E,2.f,.15f);}
        if(Id==TEXT("GraniteRing")&&Has(TEXT("Resonance"))&&FVector::DistSquared2D(C.Origin,At)>=FMath::Square(C.Radius*.5f)){Slow=FMath::Max(Slow,.25f);D->MarkEvolutionTarget(Source,E,2.f,.15f);}
        if(Id==TEXT("TidalWave")&&Has(TEXT("Crest")))D->MarkEvolutionTarget(Source,E,3.f,.15f);
        if(Id==TEXT("Undertow")&&Has(TEXT("RiptideWell"))&&Ordinary)D->MarkEvolutionTarget(Source,E,3.f,.15f);
        if(C.bHex){E->ApplyHex(4.f,0.f);D->MarkEvolutionTarget(Source,E,4.f,.2f);D->MarkEvolutionTarget(TEXT("Summon"),E,4.f,.1f);}
        float SlowDuration=3.f;
        if(Id==TEXT("BirdSwarm")||Id==TEXT("CinderTrail")||Id==TEXT("PestilentBloom"))SlowDuration=1.f;
        else if(Id==TEXT("GraniteRing"))SlowDuration=2.f;
        else if(Id==TEXT("Thornlash"))SlowDuration=ARogueEnemy::IsMajorBossKind(E->Kind)?.6f:ARogueEnemy::IsEliteKind(E->Kind)?1.2f:2.f;
        if(Slow>0.f)E->ApplySlow(FMath::Min(.8f,Slow*Resistance),SlowDuration);
        if(P.bSecondary){Hit.bAllowStatus=false;Hit.Status=FRogueStatusPayload();Hit.BleedDPS=0.f;}
        C.CapturedDamage.FindOrAdd(E)+=Hit.Amount;
        {TGuardValue<bool> Guard(D->bDispatching,true);E->TakeTypedHitFrom(Position,Hit);}
        if(P.bSharedBudget)P.SharedBudgetRemaining=FMath::Max(0.f,P.SharedBudgetRemaining-Budget);
        if(Hit.bEchoWillFollow&&!E->bDead)
        {
            float Delay=.6f;
            if(Id==TEXT("Thunderbolt"))Delay=.45f;else if(Id==TEXT("FrostNova"))Delay=.65f;
            else if(Id==TEXT("TidalWave")||Id==TEXT("FuneralRites"))Delay=.7f;
            else if(Id==TEXT("Retaliation")||Id==TEXT("FaultLine"))Delay=.5f;
            else if(Id==TEXT("SacredGround"))Delay=.8f;else if(Id==TEXT("EmberFan"))Delay=.35f;
            else if(Id==TEXT("FrozenSpikes"))Delay=.4f;
            auto* Pending=D->EvolutionEvents.FindByPredicate([&](const URogueDivinity::FEvolutionEvent& Event)
            {return Event.PowerId==Id&&Event.bIsEcho&&Event.bCapturedTargets&&FMath::IsNearlyEqual(Event.Remaining,Delay)&&Event.Origin.Equals(C.Origin,.1f);});
            if(!Pending)
            {Pending=&D->EvolutionEvents.AddDefaulted_GetRef();Pending->PowerId=Id;Pending->Origin=C.Origin;Pending->Radius=C.Radius/FMath::Max(.01f,M->Hero->Stats.AreaMultiplier*D->GetPowerAreaMultiplier(Id));Pending->Remaining=Delay;Pending->bIsEcho=Pending->bCapturedTargets=true;}
            Pending->CapturedDamage.FindOrAdd(E)+=Hit.Amount*M->Hero->Stats.GetEchoDamageMultiplier();
        }
        if(!E->bDead&&Ordinary&&!E->IsIntactShieldRingMember()&&!E->IsIntactShieldPincerMember()&&(Id==TEXT("Undertow")||(Id==TEXT("TidalWave")&&Has(TEXT("Crest")))))
        {
            const FVector Center=Id==TEXT("Undertow")?M->Hero->GetActorLocation():C.Origin;
            FVector Away=(At-Center).GetSafeNormal2D();if(Away.IsNearlyZero())Away=FVector::ForwardVector;
            const float Distance=Id==TEXT("Undertow")?(Has(TEXT("RiptideWell"))?FMath::Min(150.f,30.f*D->GetValue(Id)+60.f):FMath::Min(110.f,30.f*D->GetValue(Id))):65.f;
            E->SetActorLocation(ARogueArena::ResolveMovement(At,At+Away*Distance,E->CollisionRadius,E));
        }
    }
}

void FRoguePowerAscensionRuntime::Finish(URogueDivinity* D,FCast& C)
{
    if(!C.bFinish)return;
    const int32 First=D->EvolutionEvents.Num();
    const float Area=FMath::Max(.01f,D->Mode->Hero->Stats.AreaMultiplier*D->GetPowerAreaMultiplier(C.Id));
    // Named Echoes were captured at their real impact clocks above. This call
    // retains once-per-cast healing, counter guard and Twin Wake, then discards
    // its historical instantaneous-delivery Echo reservation to avoid a repeat.
    if(C.Id!=TEXT("StaticField")&&C.Id!=TEXT("Retaliation")&&C.Id!=TEXT("FuneralRites"))D->OnEvolutionPulse(C.Id,C.End,C.Radius/Area,C.Damage,C.Slow,C.Bleed,C.bHex,C.CapturedDamage.Num(),C.BleedingTargets);
    for(int32 I=D->EvolutionEvents.Num()-1;I>=First;--I)if(D->EvolutionEvents[I].bIsEcho)D->EvolutionEvents.RemoveAt(I);
    if(C.Id==TEXT("IonSparks")&&C.SourceTarget.IsValid()&&!C.SourceTarget->bDead&&!C.CapturedDamage.IsEmpty()&&D->HasEvolution(C.Id,TEXT("Grounding")))
    {FRogueStatusPayload Status;Status.Effect=ERogueStatusEffect::Electrified;Status.Magnitude=.15f;Status.Duration=3.f;C.SourceTarget->ApplyStatus(Status,URogueRunReport::PowerSource(C.Id));}
}

void FRoguePowerAscensionRuntime::Visual(URogueDivinity* D,const FCast& C,const FPart& P,FVector Position,float Progress,bool Active)
{
    using namespace RogueAscensionArt;
    EForm Form=EForm::Boulder;bool Custom=!P.Form.IsNone();
    if(P.Form==TEXT("SpiritBird"))Form=EForm::SpiritBird;
    else if(P.Form==TEXT("TyphonDragon"))Form=EForm::TyphonDragon;
    else if(P.Form==TEXT("Phoenix"))Form=EForm::Phoenix;
    else if(P.Form==TEXT("SeaHorse"))Form=EForm::SeaHorse;
    else if(P.Form==TEXT("WaterSerpent"))Form=EForm::WaterSerpent;
    else if(P.Form==TEXT("HydraVine"))Form=EForm::HydraVine;
    else if(P.Form==TEXT("BloomWalker"))Form=EForm::BloomWalker;
    else if(P.Form==TEXT("IcePillar"))Form=EForm::IcePillar;
    else if(P.Form==TEXT("SpectralGuardian"))Form=EForm::SpectralGuardian;
    else if(P.Form==TEXT("SpectralReaper"))Form=EForm::SpectralReaper;
    else if(P.Form==TEXT("Monolith"))Form=EForm::Monolith;
    FVector Direction=(P.To-P.From).GetSafeNormal2D();if(Direction.IsNearlyZero())Direction=FVector::ForwardVector;
    if(P.Path==EPath::ExpandingRing||P.Path==EPath::ContractingRing)
    {
        const float Reach=FVector::Dist2D(P.From,Position);
        for(int32 I=0;I<12;++I)
        {
            const FName Key(*FString::Printf(TEXT("%s.%d"),*P.Key.ToString(),I));const FVector Out=FVector::ForwardVector.RotateAngleAxis(I*30.f,FVector::UpVector);
            const FVector At=P.From+Out*Reach+FVector(0,0,P.Height);
            if(Custom)ARogueVFXSystem::SetAscensionPersistent(D->Mode,Key,Form,At,FVector2D(P.Radius*2.4f),Out,Active,Progress);
            else ARogueVFXSystem::SetPowerPersistent(D->Mode,Key,C.Id,At,FVector2D(P.Radius*2.4f),Out,Active,0,.75f);
        }
        return;
    }
    const FVector At=Position+FVector(0,0,P.Height*FMath::Sin(Progress*PI));
    if(P.bLink)
    {
        const FVector Middle=(P.From+Position)*.5f;const FName LinkKey(*FString::Printf(TEXT("%s.Link"),*P.Key.ToString()));
        if(C.Id==TEXT("Thornlash"))
            ARogueVFXSystem::SetThornVine(D->Mode,LinkKey,P.SourceTarget.IsValid()?static_cast<AActor*>(P.SourceTarget.Get()):static_cast<AActor*>(D->Mode->Hero.Get()),P.Target.Get(),P.Radius*1.4f,FMath::Min(1.f,Progress*3.f),Progress*P.Duration,Active,P.Duration);
        else if(C.Id==TEXT("PestilentBloom"))
            ARogueVFXSystem::SetThornVineWorld(D->Mode,LinkKey,P.From,Position,P.Radius*1.4f,1.f,Progress*P.Duration,Active,P.Duration);
        else ARogueVFXSystem::SetPowerPersistent(D->Mode,LinkKey,C.Id,Middle,FVector2D(FVector::Dist2D(P.From,Position),P.Radius*1.4f),Position-P.From,Active,0,.85f);
    }
    const FVector2D Size=FVector2D(FMath::Clamp(P.Radius*2.1f,24.f,110.f));
    if(Custom)ARogueVFXSystem::SetAscensionPersistent(D->Mode,P.Key,Form,At,Size,Direction,Active,Progress);
    else ARogueVFXSystem::SetPowerPersistent(D->Mode,P.Key,C.Id,At,Size,Direction,Active,0,.8f);
}

void FRoguePowerAscensionRuntime::Tick(URogueDivinity* D,float Dt)
{
    if(!D||!D->Mode||!D->Mode->Hero||D->Mode->Phase!=ERoguePhase::Playing||Dt<=0.f)return;
    TickPersistent(D,Dt);
    TGuardValue<bool> Resolving(bResolving,true);
    // Detach committed casts before callbacks can append a new event or reset a run.
    TArray<FCast> Batch=MoveTemp(Casts);Casts.Reset();
    const uint32 Generation=ResetGeneration;
    for(FCast& C:Batch)
    {
        if(Generation!=ResetGeneration)break;
        if(D->Mode->Phase!=ERoguePhase::Playing){if(D->Mode->Phase==ERoguePhase::Paused||D->Mode->Phase==ERoguePhase::ChoosingBoon)Casts.Add(MoveTemp(C));continue;}
        ActiveCast=&C;
        const float OldAge=C.Age;C.Age+=Dt;
        for(FPart& Stored:C.Parts)
        {
            if(C.Age<Stored.Start)continue;
            if(OldAge>Stored.Start+Stored.Duration){Visual(D,C,Stored,Stored.Position,1.f,false);continue;}
            const float T=FMath::Clamp((C.Age-Stored.Start)/Stored.Duration,0.f,1.f);
            const float OldT=FMath::Clamp((OldAge-Stored.Start)/Stored.Duration,0.f,1.f);
            FPart P=Stored;const FVector HeroOffset=D->Mode->Hero->GetActorLocation()-C.HeroStart;
            if(P.bFollowHero){P.From+=HeroOffset;P.To+=HeroOffset;}
            if(P.bReturn)P.To+=HeroOffset;
            if(P.SourceTarget.IsValid())P.From=P.SourceTarget->GetActorLocation();
            if(P.Target.IsValid()&&!P.Target->bDead&&(P.Path==EPath::Tracking||P.bLink))P.To=P.Target->GetActorLocation();
            if(P.Path==EPath::Beam&&P.Angle!=0.f)
            {const FVector Middle=(P.From+P.To)*.5f;P.From=Middle+(P.From-Middle).RotateAngleAxis(P.Angle*T,FVector::UpVector);P.To=Middle+(P.To-Middle).RotateAngleAxis(P.Angle*T,FVector::UpVector);}
            const FVector Forward=(P.To-P.From).GetSafeNormal2D(),Side(-Forward.Y,Forward.X,0.f);
            auto PositionAt=[&](float Time)
            {
                if(P.Path==EPath::Point)return P.From;
                if(P.Path==EPath::Spiral)return P.From+FVector(P.Arc*Time,0,0).RotateAngleAxis(P.Angle+Time*450.f,FVector::UpVector);
                if(P.Path==EPath::Orbit)return P.From+FVector(P.Arc,0,0).RotateAngleAxis(P.Angle+Time*100.f,FVector::UpVector);
                if(P.Path==EPath::ExpandingRing||P.Path==EPath::ContractingRing)return P.From+FVector(P.Arc*(P.Path==EPath::ContractingRing?1.f-Time:Time),0,0);
                if(P.Path==EPath::Beam)return FMath::Lerp(P.From,P.To,FMath::Min(1.f,Time*3.f));
                return FMath::Lerp(P.From,P.To,Time)+Side*(P.Arc*FMath::Sin(Time*PI));
            };
            FVector Next=PositionAt(T),Before=PositionAt(OldT);
            if(P.Path==EPath::Beam)Before=P.From;
            if(P.Path!=EPath::ExpandingRing&&P.Path!=EPath::ContractingRing&&P.Path!=EPath::Orbit&&P.Path!=EPath::Spiral)
                Next=ClearEndpoint(D->Mode.Get(),Before,Next,3.f);
            Stored.Position=Next;
            if(P.Path!=EPath::Point||!Stored.bDelivered)
            {
                const float AngularTravel=P.Path==EPath::Spiral?450.f:P.Path==EPath::Orbit?100.f:P.Path==EPath::Arc?90.f:0.f;
                const int32 Steps=FMath::Max(1,FMath::CeilToInt((T-OldT)*AngularTravel/8.f));
                for(int32 Step=1;Step<=Steps;++Step)
                {
                    FVector To=Step==Steps?Next:PositionAt(FMath::Lerp(OldT,T,float(Step)/Steps));
                    Deliver(D,C,P,Before,To);Before=To;
                    if(Generation!=ResetGeneration||D->Mode->Phase!=ERoguePhase::Playing)break;
                }
                // A choice menu can interrupt the target loop. Resume the
                // undelivered contacts; phase hit sets exclude prior victims.
                Stored.bDelivered=D->Mode->Phase==ERoguePhase::Playing;
            }
            Stored.SharedBudgetRemaining=P.SharedBudgetRemaining;
            if(Generation!=ResetGeneration)break;
            Visual(D,C,P,Next,T,T<1.f);
            if(D->Mode->Phase!=ERoguePhase::Playing)break;
        }
        ActiveCast=nullptr;
        if(Generation!=ResetGeneration)break;
        if(D->Mode->Phase!=ERoguePhase::Playing)
        {
            if(D->Mode->Phase==ERoguePhase::Paused||D->Mode->Phase==ERoguePhase::ChoosingBoon){C.Age=OldAge;Casts.Add(MoveTemp(C));}
            else for(const FPart& P:C.Parts)Visual(D,C,P,P.Position,1.f,false);
            continue;
        }
        if(C.Age>=C.Duration)
        {
            if(D->Mode->Phase==ERoguePhase::Playing)Finish(D,C);
            for(const FPart& P:C.Parts)Visual(D,C,P,P.Position,1.f,false);
        }
        else Casts.Add(MoveTemp(C));
    }
}

void FRoguePowerAscensionRuntime::TickPersistent(URogueDivinity* D,float Dt)
{
    const FVector Hero=D->Mode->Hero->GetActorLocation();
    for(const FName Id:{FName(TEXT("StoneWard")),FName(TEXT("CinderTrail"))})
    {
        const int32 Branch=D->GetAscensionBranch(Id);if(!Branch)continue;
        float& Clock=PersistentClocks.FindOrAdd(Id);Clock-=Dt;if(Clock>0.f)continue;
        if(Id==TEXT("StoneWard"))
        {
            Clock+=2.8f/FMath::Max(.1f,D->GetStoneWardOrbitSpeed()/112.5f);
            const float Damage=D->GetPowerBaseDamage(Id,(12.f+10.f*D->GetRank(Id))/22.f)*D->DamageScale()*D->PanDamageMultiplier();
            Begin(D,Id,Hero,Hero,100.f+10.f*D->GetValue(Id),Damage);
        }
        else if(!D->CinderPatches.IsEmpty())
        {const auto Profile=D->GetCinderTrailProfile();Clock+=Profile.TickInterval;Begin(D,Id,Hero,Hero,Profile.Radius,Profile.DamagePerTick,0.f,0.f,false,nullptr,true);}
        else Clock=.1f;
    }
}

void FRoguePowerAscensionRuntime::Reset(URogueDivinity* D)
{
    ++ResetGeneration;
    if(ActiveCast)for(const FPart& P:ActiveCast->Parts)Visual(D,*ActiveCast,P,P.Position,1.f,false);
    for(const FCast& C:Casts)for(const FPart& P:C.Parts)Visual(D,C,P,P.Position,1.f,false);
    Casts.Reset();PersistentClocks.Reset();Sequence=0;DeliveredHitCount=CommittedCastCount=0;bResolving=false;ActiveCast=nullptr;
}
void FRoguePowerAscensionRuntime::ApplyWorldOffset(const FVector& Offset)
{
    for(FCast& C:Casts){C.Origin+=Offset;C.End+=Offset;C.HeroStart+=Offset;for(FPart& P:C.Parts){P.From+=Offset;P.To+=Offset;P.Position+=Offset;P.Anchor+=Offset;}}
}
bool FRoguePowerAscensionRuntime::ContainsFootprint(FName Id,FVector Position) const
{
    if(ActiveCast&&ActiveCast->Id==Id)for(const FPart& P:ActiveCast->Parts)
        if(ActiveCast->Age>=P.Start&&ActiveCast->Age<=P.Start+P.Duration&&FVector::DistSquared2D(P.Position,Position)<=FMath::Square(P.Radius))return true;
    for(const FCast& C:Casts)if(C.Id==Id)for(const FPart& P:C.Parts)
        if(C.Age>=P.Start&&C.Age<=P.Start+P.Duration&&FVector::DistSquared2D(P.Position,Position)<=FMath::Square(P.Radius))return true;
    return false;
}
TArray<FRogueAscensionCastSnapshot> FRoguePowerAscensionRuntime::GetSnapshots() const
{
    TArray<FRogueAscensionCastSnapshot> Result;
    for(const FCast& C:Casts){FRogueAscensionCastSnapshot& S=Result.AddDefaulted_GetRef();S.PowerId=C.Id;S.Branch=C.Branch;S.Parts=C.Parts.Num();S.DeliveredHits=C.DeliveredHits;S.Age=C.Age;S.Duration=C.Duration;S.SourceDamage=C.Damage;S.Origin=C.Origin;}
    return Result;
}
