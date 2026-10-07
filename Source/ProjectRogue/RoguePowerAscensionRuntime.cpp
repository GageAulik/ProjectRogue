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
#include "RogueAscensionDamage.h"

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
    TSet<ARogueEnemy*> Seen;
    for(ARogueEnemy* E:Mode->Enemies)
        if(IsValid(E)&&!E->bDead&&!Seen.Contains(E))
        {
            Seen.Add(E);
            if(FVector::DistSquared2D(Center,E->GetActorLocation())<=FMath::Square(Range+E->CollisionRadius)&&
                ARogueHero::HasClearMeleePath(Mode,Center,E->GetActorLocation(),4.f))Result.Add(E);
        }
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
    C.Radius=FMath::Max(1.f,Radius*Area);C.Damage=RogueAscensionDamage::FromParent(Damage*(bAlreadyScaled?1.f:D->GetPowerDamageMultiplier(Id)));
    C.Slow=Slow;C.Bleed=RogueAscensionDamage::FromParent(Bleed*(bAlreadyScaled?1.f:D->GetPowerDamageMultiplier(Id)));C.bHex=bHex;
    C.StatusDPS=RogueAscensionDamage::FromParent((2.f+2.f*D->GetValue(Id))*D->DamageScale()*D->GetPowerDamageMultiplier(Id));
    if(Id==TEXT("IonSparks"))C.SourceTarget=D->Mode->FindNearestEnemy(Origin,24.f);
    if(Id==TEXT("SearingBrand"))
    {C.StatusDPS=RogueAscensionDamage::FromParent((3.f+2.f*D->GetValue(Id))*D->DamageScale()*D->GetPowerDamageMultiplier(Id));C.StatusDuration=D->HasEvolution(Id,TEXT("LingeringBrand"))?5.f:3.f;}
    // Sacred Ground's unevolved pulse already shares its damage among nearby
    // victims. Capture that parent component once; transformed contacts never
    // divide their fraction among their own projectiles or recipients.
    if(Id==TEXT("SacredGround"))
    {
        TSet<ARogueEnemy*> Victims;
        for(ARogueEnemy* E:D->Mode->Enemies)if(IsValid(E)&&!E->bDead&&
            FVector::DistSquared2D(Origin,E->GetActorLocation())<=FMath::Square(C.Radius+E->CollisionRadius)&&
            ARogueHero::HasClearMeleePath(D->Mode.Get(),Origin,E->GetActorLocation(),4.f))Victims.Add(E);
        C.Damage/=FMath::Max(1,Victims.Num());
    }
    Build(D,C,Target);
    if(C.Parts.IsEmpty())return false;
    if(Id==TEXT("Retaliation")&&D->HasEvolution(Id,TEXT("Resolve")))D->EvolutionGuardRemaining=FMath::Max(D->EvolutionGuardRemaining,1.5f);
    if(Id==TEXT("FuneralRites")&&D->HasEvolution(Id,TEXT("Communion")))D->Mode->Hero->TryRestoreLife(.1f,TEXT("Power.FuneralRites.Communion"),8.f);
    if(Id==TEXT("StaticField")&&D->HasEvolution(Id,TEXT("Echo")))
    {
        for(int32 Pulse=0;Pulse<C.PulseCount;++Pulse)
            if(++D->EvolutionCastCounts.FindOrAdd(Id)%3==0)
            {if(Branch==1)C.NamedEchoGroups.Add(Pulse);else for(int32 Part=0;Part<4;++Part)C.NamedEchoGroups.Add(Pulse*4+Part);}
    }
    // Additional releases inherit the source's offensive cadence. Keep their
    // authored travel/pose durations intact; Momentum controls travel speed.
    // Static and Bloom already resolve their recurring intervals in Build.
    const float ReleaseTempo=(Id==TEXT("StaticField")||Id==TEXT("PestilentBloom"))?1.f:D->GetPowerInterval(Id,1.f);
    for(FPart& P:C.Parts)
    {
        P.Start*=ReleaseTempo;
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
    const float Reach=1.f+D->GetPowerUpgradeValue(Id,TEXT("Range"));
    const float TargetRange=Id==TEXT("DivineReprisal")?(Has(TEXT("Crossfire"))?700.f:FMath::Max(600.f*Area,R*1.8f)):FMath::Max(800.f*Area*Reach,R*2.f);
    auto Candidates=OrderedTargets(M,C.Origin,TargetRange);
    // Cover separate packs before assigning another attack to the same cluster.
    // Only the first twelve destinations are needed; avoid sorting a full horde.
    if(Id==TEXT("StaticField")||Id==TEXT("FrostNova")||((Id==TEXT("BloodNova")||Id==TEXT("FrozenSpikes"))&&!A))
    {
        if(Id==TEXT("BloodNova"))Candidates.StableSort([](const ARogueEnemy& X,const ARogueEnemy& Y){return X.IsBleeding()&&!Y.IsBleeding();});
        TArray<ARogueEnemy*> Spread;
        while(!Candidates.IsEmpty()&&Spread.Num()<12)
        {
            int32 Best=0;double BestSeparation=-1.0;
            for(int32 I=0;I<Candidates.Num()&&!Spread.IsEmpty();++I)
            {
                double Nearest=MAX_dbl;
                for(auto* Chosen:Spread)Nearest=FMath::Min(Nearest,FVector::DistSquared2D(Chosen->GetActorLocation(),Candidates[I]->GetActorLocation()));
                if(Id==TEXT("BloodNova")&&Candidates[I]->IsBleeding())Nearest*=1.15;
                if(Nearest>BestSeparation){BestSeparation=Nearest;Best=I;}
            }
            Spread.Add(Candidates[Best]);Candidates.RemoveAt(Best);
        }
        Spread.Append(Candidates);Candidates=MoveTemp(Spread);
    }
    auto Point=[&](int32 Index,float Distance)->FVector{return !Candidates.IsEmpty()?Candidates[Index%Candidates.Num()]->GetActorLocation():C.Origin+Aim.RotateAngleAxis(Index*47.f,FVector::UpVector)*Distance;};
    auto Add=[&](EPath Path,FName Form,FVector From,FVector To,float Start,float Duration,float Width,int32 Group)->FPart&
    {FPart& P=C.Parts.AddDefaulted_GetRef();P.Path=Path;P.Form=Form;P.From=P.Anchor=From;P.To=ClearEndpoint(D->Mode.Get(),From,To);P.Start=Start;P.Duration=FMath::Max(.03f,Duration);P.Radius=FMath::Max(2.f,Width);P.Group=Group;P.HitGroup=C.Parts.Num()-1;P.SeekRange=TargetRange;return P;};
    auto Disc=[&](FName Form,FVector At,float Delay,float Width,int32 Group)->FPart&
    {return Add(EPath::Point,Form,At,At,Delay,.22f,Width,Group);};
    auto Ring=[&](FName Form,FVector At,float Delay,float Duration,float Reach,int32 Group,bool Inward=false)->FPart&
    {FPart& P=Add(Inward?EPath::ContractingRing:EPath::ExpandingRing,Form,At,At,Delay,Duration,26.f*Area,Group);P.Arc=Reach;return P;};
    auto Seek=[&](FPart& P,int32 Index,bool Lock=false)
    {P.bSeek=true;P.bLockOnRelease=Lock;if(!Candidates.IsEmpty())P.Target=Candidates[Index%Candidates.Num()];};
    if(Id==TEXT("Thunderbolt")||Id==TEXT("IonSparks"))
    {
        const bool Ion=Id==TEXT("IonSparks");
        if(C.SourceTarget.IsValid())Candidates.Remove(C.SourceTarget.Get());
        // A transformed spark concentrates on the critical-hit victim when
        // there is no other valid enemy. Ordinary sparks keep their old trigger;
        // normal networks still exclude their original departure victim.
        if(Ion&&Candidates.IsEmpty()&&C.SourceTarget.IsValid()&&!C.SourceTarget->bDead)
        {Candidates.Add(C.SourceTarget.Get());C.SourceTarget.Reset();}
        if(Target&&Target!=C.SourceTarget.Get()&&!Target->bDead){Candidates.Remove(Target);Candidates.Insert(Target,0);}
        const int32 Investment=Ion?(Has(TEXT("Fork"))?1:0):D->GetRank(TEXT("Stormchain"));
        const float ChainRange=(Ion?420.f:380.f+30.f*D->GetValue(TEXT("HighVoltage")))*Area*Reach;
        const int32 Waves=Ion?(A?2:3):(A?2+Investment:6+2*Investment);
        const int32 Generations=Ion?3+Investment:3+Investment;
        const int32 Fanout=2+Investment;
        const int32 PerWave=Ion?10+6*Investment:(A?16+16*Investment:5+8*Investment);
        // Building a cast does not move or damage enemies. Reuse each node's
        // stable nearest-first neighborhood across waves of this commitment;
        // later casts still query the live population and terrain afresh.
        TMap<ARogueEnemy*,TArray<ARogueEnemy*>> Neighborhoods;
        // Each wave has a finite frontier and one visited set. Nodes reserve
        // their target before branching; a chain never loops back into itself.
        // Explicit later storm waves are new attacks, not recursive procs.
        for(int32 Wave=0;Wave<Waves&&!Candidates.IsEmpty();++Wave)
        {
            TArray<ARogueEnemy*> Frontier;TArray<int32> Depths;TSet<ARogueEnemy*> Visited;
            ARogueEnemy* First=Candidates[Wave%Candidates.Num()];Frontier.Add(First);Depths.Add(0);Visited.Add(First);
            const float Release=Wave*(Ion?.3f:(A?.42f:.28f))/Speed;
            auto& Root=Add(EPath::Beam,NAME_None,C.Origin,First->GetActorLocation(),Release,.18f/Speed,24.f*Area,Wave);
            Root.bLink=Root.bEndpointOnly=true;Root.Target=First;Root.HitGroup=-1000-Wave;
            for(int32 Node=0;Node<Frontier.Num()&&Frontier.Num()<PerWave;++Node)
            {
                if(Depths[Node]>=Generations)continue;
                auto* Neighbors=Neighborhoods.Find(Frontier[Node]);
                if(!Neighbors)Neighbors=&Neighborhoods.Add(Frontier[Node],OrderedTargets(M,Frontier[Node]->GetActorLocation(),ChainRange));
                int32 Children=0;
                for(auto* Next:*Neighbors)
                {
                    if(Next==C.SourceTarget.Get()||Visited.Contains(Next))continue;
                    Visited.Add(Next);Frontier.Add(Next);Depths.Add(Depths[Node]+1);
                    auto& Arc=Add(EPath::Beam,NAME_None,Frontier[Node]->GetActorLocation(),Next->GetActorLocation(),Release+Depths.Last()*.09f/Speed,.18f/Speed,22.f*Area,Wave);
                    Arc.bLink=Arc.bEndpointOnly=true;Arc.Target=Next;Arc.SourceTarget=Frontier[Node];Arc.HitGroup=Arc.RequiredHitGroup=-1000-Wave;
                    if(++Children>=Fanout||Frontier.Num()>=PerWave)break;
                }
            }
            if(!A)
            {
                // The loom sends real traveling surges over every reserved link;
                // a storm column discharges on its live victim after branching.
                if(Ion)for(int32 Node=0;Node<Frontier.Num();++Node)
                {auto& Surge=Add(EPath::Tracking,NAME_None,C.Origin,Frontier[Node]->GetActorLocation(),Release+.35f,.3f/Speed,35.f*Area,100+Wave);Surge.Target=Frontier[Node];Surge.bSeek=Surge.bLink=Surge.bEndpointOnly=true;}
                else {auto& Strike=Disc(NAME_None,First->GetActorLocation(),Release+.32f,100.f*Area,100+Wave);Seek(Strike,Wave,true);Strike.Height=180.f;}
            }
        }
        if(A&&!Ion)for(int32 Strike=0;Strike<3+2*Investment;++Strike)
        {auto& Overload=Disc(NAME_None,Point(Strike,R),.45f+Strike*.18f,105.f*Area,200+Strike);Seek(Overload,Strike,true);Overload.Height=180.f;}
        if(Ion)for(auto& Part:C.Parts)Part.ExcludedTarget=C.SourceTarget;
        if(!Ion&&Has(TEXT("Conduction"))&&Target&&Target->GetStatusRemaining(ERogueStatusEffect::Electrified)>0.f)
        {auto Neighbors=OrderedTargets(M,Target->GetActorLocation(),140.f);Neighbors.Remove(Target);for(int32 I=0;I<FMath::Min(3,Neighbors.Num());++I){auto& Arc=Add(EPath::Beam,NAME_None,Target->GetActorLocation(),Neighbors[I]->GetActorLocation(),.12f,.2f,14.f*Area,500);Arc.ParentDamageRatio=.4f;Arc.bLink=Arc.bSecondary=Arc.bEndpointOnly=true;Arc.Target=Neighbors[I];}}
    }
    else if(Id==TEXT("StaticField"))
    {
        const float PulseGap=D->GetPowerInterval(Id,.9f);
        const int32 Beats=FMath::Max(3,FMath::CeilToInt(2.65f/PulseGap));C.PulseCount=Beats;
        if(A)
        {
            for(int32 Beat=0;Beat<Beats;++Beat)
            {
              for(int32 I=0;I<3;++I)
              {
                const FVector Center=ClearEndpoint(D->Mode.Get(),C.Origin,Point(Beat,R));const FVector V=FVector(R*.65f,0,0).RotateAngleAxis(I*120.f+Beat*40.f,FVector::UpVector);const FVector W=V.RotateAngleAxis(120.f,FVector::UpVector);
                auto& P=Add(EPath::Beam,NAME_None,Center+V,Center+W,Beat*PulseGap,.75f/Speed,35.f*Area,Beat);P.Anchor=Center;P.bLink=true;P.Angle=70.f;
                auto& Inward=Add(EPath::Tracking,NAME_None,Center+V,Point(Beat*3+I,R),Beat*PulseGap+.25f/Speed,.4f/Speed,40.f*Area,Beat);Seek(Inward,Beat*3+I);Inward.bLink=true;
              }
              auto& Pulse=Disc(NAME_None,Point(Beat,R),Beat*PulseGap,R*.8f,Beat);Seek(Pulse,Beat,true);
            }
        }
        else
        {
            for(int32 Beat=0;Beat<Beats;++Beat)
            {const FVector At=Point(Beat,200.f+Beat*80.f);auto& Core=Add(EPath::Tracking,NAME_None,Beat?Point(Beat-1,200.f):C.Origin,At,Beat*PulseGap,.85f/Speed,65.f*Area,Beat*4);Seek(Core,Beat);
                auto& Pulse=Disc(NAME_None,At,Beat*PulseGap+.85f/Speed,R*.95f,Beat*4);Seek(Pulse,Beat,true);
                for(int32 I=0;I<3;++I){auto& Satellite=Add(EPath::Arc,NAME_None,At,Point(Beat+I+1,R),Beat*PulseGap+.6f/Speed,.35f/Speed,32.f*Area,Beat*4+I+1);Satellite.Arc=(I-1)*70.f;Seek(Satellite,Beat+I+1);}
            }auto& Discharge=Disc(NAME_None,Point(Beats-1,360.f),(Beats-1)*PulseGap+.95f/Speed,R*1.25f,Beats*4);Seek(Discharge,Beats-1,true);
        }
    }
    else if(Id==TEXT("BloodNova"))
    {
        if(A)
        {
            for(int32 Beat=0;Beat<3;++Beat)for(int32 I=0;I<6;++I){auto& P=Add(EPath::Spiral,NAME_None,C.Origin,C.Origin,Beat*.28f,.95f,58.f*Area,Beat);P.HitGroup=Beat;P.Angle=I*60.f+Beat*20.f;P.Arc=R*1.3f;P.bFollowHero=true;}
            auto& Collapse=Ring(NAME_None,C.Origin,1.35f,.4f,R*1.4f,4,true);Collapse.HitGroup=4;Collapse.bFollowHero=true;
        }
        else
        {
            for(int32 I=0;I<8;++I){const FVector Out=Aim.RotateAngleAxis(I*45.f,FVector::UpVector);const FVector At=C.Origin+Out*60.f;const int32 Wave=I%3;auto& P=Add(EPath::Line,NAME_None,At,Point(I,R*1.4f),.22f+Wave*.18f,.55f,45.f*Area,Wave);P.HitGroup=Wave;Seek(P,I);P.Height=50.f;}
        }
    }
    else if(Id==TEXT("FrostNova"))
    {
        if(A)for(int32 I=0;I<8;++I){const FVector End=Point(I,R);auto& Lance=Add(EPath::Tracking,TEXT("IcePillar"),C.Origin,End,.12f,.6f,38.f*Area,0);Lance.HitGroup=0;Seek(Lance,I);auto& Crystal=Disc(TEXT("IcePillar"),End,.76f,100.f*Area,1);Crystal.HitGroup=1;Seek(Crystal,I,true);}
        else{Ring(TEXT("IcePillar"),C.Origin,0.f,.5f,R*1.25f,0).HitGroup=0;for(int32 I=0;I<10;++I){auto& Crystal=Disc(TEXT("IcePillar"),Point(I,R*.8f),.58f+I*.07f,110.f*Area,1);Crystal.HitGroup=1;Seek(Crystal,I,true);}}
    }
    else if(Id==TEXT("TidalWave")||Id==TEXT("Riptide"))
    {
        const bool Lance=Id==TEXT("Riptide");
        // Follow-up phases start where the outward attack can actually reach.
        // The requested range can lie beyond a wall or the arena boundary.
        const FVector End=ClearEndpoint(M,C.Origin,C.End.Equals(C.Origin)?C.Origin+Aim*500.f*Area:C.End);
        const float Duration=FMath::Max(.25f,float(FVector::Dist2D(C.Origin,End))/(Lance?700.f:500.f)/Speed);
        if(A)
        {for(int32 I=-1;I<=1;++I){const FVector From=C.Origin+Side*I*(Lance?18.f:R*.7f);auto& P=Add(EPath::Arc,Lance?TEXT("WaterSerpent"):TEXT("SeaHorse"),From,End+Side*I*(Lance?0.f:R*.7f),0.f,Duration,Lance?40.f*Area:R*.6f,0);P.Arc=I*(Lance?120.f:30.f)*Area;}Disc(NAME_None,End,Duration,.6f*R+(Lance?110.f*Area:0.f),1);}
        else if(Lance)
        {
            auto& P=Add(EPath::Arc,TEXT("WaterSerpent"),C.Origin,End,0.f,Duration,65.f*Area,0);P.Arc=135.f*Area;
            Disc(TEXT("WaterSerpent"),End,Duration,.8f*R+100.f*Area,1);
            auto& Pursuit=Add(EPath::Tracking,TEXT("WaterSerpent"),End,Point(0,R),Duration+.1f,.4f/Speed,65.f*Area,2);Seek(Pursuit,0);Pursuit.Arc=-90.f*Area;
        }
        else
        {Add(EPath::Line,NAME_None,C.Origin,End,0.f,Duration,R*.85f,0);auto& P=Add(EPath::Arc,NAME_None,End,End+Aim*120.f*Area,Duration,.6f,R,1);P.Height=130.f;}
    }
    else if(Id==TEXT("Undertow"))
    {
        if(A)for(int32 I=0;I<5;++I){auto& P=Ring(NAME_None,C.Origin,I*.25f,.5f,R*(1.f+I*.12f),I);P.bFollowHero=true;}
        else{for(int32 I=0;I<8;++I){auto& Geyser=Disc(TEXT("WaterSerpent"),Point(I,R*.65f),.18f+I*.08f,105.f*Area,0);Seek(Geyser,I,true);}Ring(NAME_None,C.Origin,.85f,.45f,R*1.3f,1);}
    }
    else if(Id==TEXT("Retaliation"))
    {
        if(A){auto& P=Add(EPath::Beam,TEXT("SpectralGuardian"),C.Origin-Side*R*.7f,C.Origin+Side*R*.7f,0.f,.25f,90.f*Area,0);P.Height=25.f;Add(EPath::Line,TEXT("SpectralGuardian"),C.Origin,C.Origin+Aim*R*1.5f,.25f,.35f,90.f*Area,1);}
        else for(int32 I=0;I<7;++I){const FVector Direction=Aim.RotateAngleAxis((I-3)*25.f,FVector::UpVector);Add(EPath::Line,TEXT("SpectralGuardian"),C.Origin+Direction*25.f,Point(I,R*1.3f),I*.065f,.4f,45.f*Area,0);Seek(C.Parts.Last(),I);}
    }
    else if(Id==TEXT("SacredGround"))
    {
        // Each real contact inherits the captured parent pulse fraction.
        // Healing remains once per cast and independent of offensive damage.
        if(A)for(int32 Beat=0;Beat<3;++Beat)for(int32 I=0;I<4;++I)
        {
            const FVector From=C.Origin+Aim.RotateAngleAxis(I*90.f,FVector::UpVector)*R*.45f;
            auto& March=Add(EPath::Tracking,TEXT("SpectralGuardian"),From,Point(Beat*4+I,R),Beat*.55f,.45f,85.f*Area,Beat);
            Seek(March,Beat*4+I);March.bFollowHero=true;
            auto& Sweep=Ring(TEXT("SpectralGuardian"),Point(Beat*4+I,R),Beat*.55f+.45f,.35f,R*.5f,20+Beat);Seek(Sweep,Beat*4+I,true);
        }
        else for(int32 Beat=0;Beat<3;++Beat)for(int32 I=0;I<4;++I)
        {
            const int32 Index=Beat*4+I;const float Release=.18f+Beat*.6f+I*.075f;
            auto& Pillar=Disc(TEXT("SpectralGuardian"),Point(Index,R),Release,95.f*Area,Index);Seek(Pillar,Index,true);Pillar.Height=100.f;Pillar.Duration=.32f;
            auto& Judgment=Add(EPath::Beam,NAME_None,Point(Index,R),Point(Index+1,R),Release+.24f,.22f,32.f*Area,100+Index);
            Judgment.bLink=true;Seek(Judgment,Index+1);if(!Candidates.IsEmpty())Judgment.SourceTarget=Candidates[Index%Candidates.Num()];
            auto& EchoingImpact=Disc(TEXT("SpectralGuardian"),Point(Index+1,R),Release+.45f,110.f*Area,200+Index);Seek(EchoingImpact,Index+1,true);EchoingImpact.Height=55.f;
        }
    }
    else if(Id==TEXT("DivineReprisal"))
    {
        for(int32 I=0;I<2;++I)
        {const FVector Start=C.Origin+Side*(I?50.f:-50.f);
            const FVector End=!A&&!Candidates.IsEmpty()?Point(Has(TEXT("Crossfire"))?I:0,450.f*Area):(Has(TEXT("Crossfire"))?Point(I,450.f*Area):C.End+Side*(I?50.f:-50.f));
            if(A){auto& Guard=Add(EPath::Orbit,TEXT("SpectralGuardian"),C.Origin,C.Origin,0.f,.45f,22.f*Area,I);Guard.bHarmless=true;Guard.Angle=I*180.f;Guard.Arc=65.f*Area;auto& Launch=Add(EPath::Tracking,TEXT("SpectralGuardian"),Start,End,.45f,.55f/Speed,42.f*Area,I);Seek(Launch,Has(TEXT("Crossfire"))?I:0);}
            else{Add(EPath::Line,NAME_None,Start,End,0.f,.45f/Speed,42.f*Area,I);auto& P=Add(EPath::Beam,NAME_None,End-Side*100.f*Area,End+Side*100.f*Area,.6f,.3f,42.f*Area,2+I);P.bLink=true;}
        }
    }
    else if(Id==TEXT("FuneralRites"))
    {
        if(A)for(int32 I=0;I<3;++I){auto& P=Ring(TEXT("SpectralReaper"),C.Origin,I*.4f,.55f,R*(1.f+.35f*I),I);P.Height=20.f;}
        else{const FVector End=Point(0,R*1.6f);auto& Procession=Add(EPath::Tracking,TEXT("SpectralReaper"),C.Origin,End,0.f,.8f,85.f*Area,0);Seek(Procession,0);auto& Impact=Disc(TEXT("SpectralReaper"),End,.8f,R*1.3f,1);Seek(Impact,0,true);}
    }
    else if(Id==TEXT("Thornlash"))
    {
        const int32 Count=FMath::Min(Candidates.Num(),D->GetThornlashRayCount());FVector Previous=C.Origin;
        TSet<ARogueEnemy*> Reserved;
        for(int32 I=0;I<Count;++I)Reserved.Add(Candidates[I]);
        // Branches reserve distinct victims outside all opening vine paths.
        for(auto* E:Candidates)for(int32 I=0;I<Count;++I)
        {float Fraction=0.f;const FVector From=A||I==0?C.Origin:Point(I-1,R);if(ARogueProjectile::SegmentHitsCircle(From,Point(I,R),E->GetActorLocation(),36.f*Area+E->CollisionRadius,Fraction)){Reserved.Add(E);break;}}
        for(int32 I=0;I<Count;++I)
        {
            const FVector End=Point(I,R);auto& P=Add(EPath::Beam,TEXT("HydraVine"),A?C.Origin:Previous,End,I*(A?.015f:.12f),.3f/Speed,36.f*Area,0);P.HitGroup=0;P.bLink=true;Seek(P,I);P.bFollowHero=A||I==0;if(!A&&I)P.SourceTarget=Candidates[I-1];
            if(A)for(int32 Bite=1;Bite<3;++Bite){auto& Snap=Add(EPath::Beam,TEXT("HydraVine"),C.Origin,End,(I*.015f+Bite*.32f)/Speed,.24f/Speed,32.f*Area,Bite);Snap.HitGroup=Bite;Snap.bLink=Snap.bFollowHero=true;Seek(Snap,I);}
            else{auto& Cut=Add(EPath::Beam,TEXT("HydraVine"),Previous,End,.65f,.28f/Speed,44.f*Area,1);Cut.HitGroup=1;Cut.bLink=true;Seek(Cut,I);Cut.bFollowHero=I==0;if(I)Cut.SourceTarget=Candidates[I-1];}
            if(Has(TEXT("Branching")))
            {
                auto Neighbors=OrderedTargets(M,End,100.f+12.f*Area);int32 Used=0;
                for(auto* E:Neighbors)if(!Reserved.Contains(E))
                {Reserved.Add(E);const float Delay=FMath::Max(.32f+I*.015f,(A?0.f:(Count-1)*.12f)+.3f/Speed);auto& B=Add(EPath::Beam,TEXT("HydraVine"),End,E->GetActorLocation(),Delay,.2f/Speed,20.f*Area,3);B.ParentDamageRatio=.4f;B.HitGroup=3;B.bLink=B.bEndpointOnly=true;B.bCanEcho=false;B.Target=E;B.SourceTarget=Candidates[I];if(++Used==2)break;}
            }
            Previous=End;
        }
    }
    else if(Id==TEXT("BirdSwarm"))
    {
        const int32 Count=A?12:5;
        for(int32 I=0;I<Count;++I)
        {const FVector Out=Aim.RotateAngleAxis(I*360.f/Count,FVector::UpVector),From=C.Origin+Out*R*.65f,Focus=Point(I,R*1.7f);
            FVector FlightDirection=(Focus-From).GetSafeNormal2D();if(FlightDirection.IsNearlyZero())FlightDirection=Out;
            const FVector End=ClearEndpoint(M,From,A?Focus+FlightDirection*R*.85f:Focus);
            auto& P=Add(A?EPath::Line:EPath::Arc,TEXT("SpiritBird"),From,End,I*.025f,.4f, A?36.f*Area:80.f*Area,0);P.Arc=A?0.f:(I-1)*R*.75f;P.Height=20.f;
            auto& Back=Add(EPath::Arc,TEXT("SpiritBird"),End,From,.45f+I*.025f,.3f,30.f*Area,1);Back.bReturn=true;Back.Arc=40.f;Back.Height=20.f;}
    }
    else if(Id==TEXT("StoneWard"))
    {
        C.bFinish=false;
        if(A){const int32 Count=FMath::Max(1,D->GetStoneWardCount());for(int32 I=0;I<Count;++I){auto& Boulder=Add(EPath::Tracking,TEXT("Boulder"),C.Origin,Point(I,500.f*Area),I*.05f,1.15f/Speed,68.f*Area,I);Seek(Boulder,I);auto& Impact=Disc(TEXT("Boulder"),Point(I,R),I*.05f+1.15f/Speed,100.f*Area,20+I);Seek(Impact,I,true);}}
        else{for(int32 Beat=0;Beat<3;++Beat){auto& P=Ring(TEXT("Boulder"),C.Origin,Beat*.25f,.45f,R*2.f,Beat);P.Angle=25.f;}for(int32 I=0;I<D->GetStoneWardCount();++I){auto& Impact=Disc(TEXT("Monolith"),Point(I,R),.3f+I*.08f,85.f*Area,10+I);Seek(Impact,I,true);}}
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
        {for(int32 I=0;I<6;++I){const FVector To=Brand?End: C.Origin+Aim.RotateAngleAxis(-25.f+I*10.f,FVector::UpVector)*R*1.4f;auto& P=Add(EPath::Beam,TEXT("TyphonDragon"),C.Origin,To,I*.16f/Speed,.18f/Speed,55.f*Area,I);P.bLink=true;Seek(P,Brand?0:I);}}
        else
        {if(Brand)Disc(TEXT("Phoenix"),End,0.f,65.f*Area,0);auto& P=Add(EPath::Arc,TEXT("Phoenix"),C.Origin,End,Brand?.2f:0.f,.65f/Speed,70.f*Area,0);P.Height=120.f;P.Arc=65.f;Seek(P,0);auto& Landing=Disc(TEXT("Phoenix"),End,(Brand?.2f:0.f)+.65f/Speed,140.f*Area,1);Seek(Landing,0,true);for(int32 Beat=0;Beat<3;++Beat){auto& Fire=Disc(TEXT("Phoenix"),End,(Brand?.2f:0.f)+.85f/Speed+Beat*.25f,110.f*Area,10+Beat);Seek(Fire,0,true);}}
        if(Brand&&Has(TEXT("Flashover"))&&Target&&Target->GetStatusRemaining(ERogueStatusEffect::Burning)>0.f)
        {auto& P=Disc(TEXT("Phoenix"),End,1.1f,90.f*Area,8);P.ParentDamageRatio=.35f;P.bSecondary=true;}
    }
    else if(Id==TEXT("CinderTrail"))
    {
        C.bFinish=false;
        if(A)
        {const int32 Count=D->CinderPatches.Num();if(Count==1)Disc(NAME_None,D->CinderPatches[0].Origin,0.f,R,0);for(int32 I=1;I<Count;++I){auto& P=Add(EPath::Line,NAME_None,D->CinderPatches[I-1].Origin,D->CinderPatches[I].Origin,I*.015f,.18f,R*.85f,0);P.Height=5.f;}}
        else for(int32 I=0;I<(Candidates.IsEmpty()?0:4+FMath::Min(4,D->CinderPatches.Num()));++I)
        {const FVector Start=D->CinderPatches.IsEmpty()?C.Origin:D->CinderPatches[I%D->CinderPatches.Num()].Origin;auto& P=Add(EPath::Tracking,TEXT("Phoenix"),Start,Point(I,R*3.f),I*.05f,.7f,38.f*Area,0);Seek(P,I);}
    }
    else if(Id==TEXT("FaultLine"))
    {
        if(A)
        {for(int32 I=0;I<6;++I)Disc(TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Aim*R*(I+1)/6.f),I*.13f/Speed,90.f*Area,0);Disc(TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Aim*R),.85f/Speed,155.f*Area,1);}
        else
        {for(int32 Beat=0;Beat<4;++Beat){auto& P=Add(EPath::Beam,NAME_None,C.Origin,C.Origin+Aim*R,Beat*.35f/Speed,.3f/Speed,70.f*Area,Beat);P.bLink=true;}Disc(TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,C.Origin+Aim*R*.6f),1.5f/Speed,150.f*Area,5);}
    }
    else if(Id==TEXT("GraniteRing"))
    {
        if(A)for(int32 I=0;I<10;++I){const FVector End=C.Origin+Aim.RotateAngleAxis(I*36.f,FVector::UpVector)*R;Add(EPath::Line,TEXT("Boulder"),C.Origin,End,0.f,.9f/Speed,58.f*Area,0);if(Has(TEXT("ReturnWave")))Add(EPath::Line,TEXT("Boulder"),ClearEndpoint(D->Mode.Get(),C.Origin,End),C.Origin,.9f/Speed,.75f/Speed,38.f*Area,1).ParentDamageRatio=.5f;auto& Shard=Add(EPath::Tracking,TEXT("Boulder"),ClearEndpoint(M,C.Origin,End),Point(I,R),.9f/Speed,.35f/Speed,40.f*Area,2);Seek(Shard,I);}
        else{Ring(TEXT("Boulder"),C.Origin,0.f,.55f/Speed,R,0);Ring(TEXT("Boulder"),C.Origin,.6f/Speed,.65f/Speed,R,1,true);Disc(TEXT("Boulder"),C.Origin,1.3f/Speed,R*.8f,2);if(Has(TEXT("ReturnWave")))Ring(TEXT("Boulder"),C.Origin,1.55f/Speed,.5f/Speed,R,3).ParentDamageRatio=.5f;}
    }
    else if(Id==TEXT("PestilentBloom"))
    {
        const float Growth=1.f/(1.f+D->GetPowerUpgradeValue(Id,TEXT("GrowthSpeed")));
        const float PulseInterval=D->GetPowerInterval(Id,.5f);
        const int32 Pulses=FMath::CeilToInt(4.f/PulseInterval);
        if(A)
        {
            FVector Before=C.End;
            for(int32 Beat=0;Beat<Pulses;++Beat)
            {
                const FVector Goal=Point(Beat%FMath::Max(1,Candidates.Num()),R*1.5f);
                const FVector At=ClearEndpoint(D->Mode.Get(),Before,Before+(Goal-Before).GetClampedToMaxSize2D(130.f));
                Add(EPath::Line,TEXT("BloomWalker"),Before,At,.3f+Beat*PulseInterval,PulseInterval,R*FMath::Clamp((Beat*PulseInterval+.3f)/Growth,.25f,1.f),Beat).VisualSlot=0;
                auto& Spore=Add(EPath::Tracking,NAME_None,At,Point(Beat,R),.3f+Beat*PulseInterval,.28f,40.f*Area,100+Beat);Seek(Spore,Beat);
                Before=At;
            }
        }
        else
        {
            for(int32 I=0;I<4;++I)
            {
                const FVector At=ClearEndpoint(D->Mode.Get(),C.End,C.End+Aim.RotateAngleAxis(I*90.f,FVector::UpVector)*R*.55f);
                auto& Root=Add(EPath::Beam,TEXT("BloomWalker"),C.End,At,.1f,4.1f,12.f*Area,100);Root.bLink=Root.bHarmless=true;
                for(int32 Beat=0;Beat<Pulses;++Beat){auto& P=Disc(TEXT("BloomWalker"),At,.3f+Beat*PulseInterval,R*.65f*FMath::Clamp((Beat*PulseInterval+.3f)/Growth,.25f,1.f),Beat);P.Height=15.f;P.Duration=PulseInterval;P.VisualSlot=I;}
            }
        }
    }
    else if(Id==TEXT("FrozenSpikes"))
    {
        const int32 Paths=A?1:FMath::Min(3,FMath::Max(1,Candidates.Num()));
        for(int32 Path=0;Path<Paths;++Path)
        {
            const FVector Destination=A?C.Origin+Aim*R:Point(Path,R),Direction=(Destination-C.Origin).GetSafeNormal2D();
            for(int32 I=0;I<6;++I)
            {
                const FVector At=ClearEndpoint(D->Mode.Get(),C.Origin,FMath::Lerp(C.Origin,Destination,float(I+1)/6.f));
                auto& Pillar=Disc(TEXT("IcePillar"),At,.12f+I*.13f,90.f*Area,0);if(!A&&I==5)Seek(Pillar,Path,true);
                if(A)Add(EPath::Line,TEXT("IcePillar"),At,At+Direction*130.f*Area,.25f+I*.13f,.3f,35.f*Area,1);
            }
            if(!A){auto& Cluster=Disc(TEXT("IcePillar"),Destination,1.f,130.f*Area,1);Seek(Cluster,Path,true);}
        }
    }
}

void FRoguePowerAscensionRuntime::Deliver(URogueDivinity* D,FCast& C,FPart& P,FVector Before,FVector Position)
{
    if(P.bHarmless||C.Damage<=0.f)return;
    if(P.RequiredHitGroup!=INDEX_NONE)
    {
        const auto* PreviousHits=C.Hits.Find(P.RequiredHitGroup);
        if(!PreviousHits||!PreviousHits->Contains(P.SourceTarget))return;
    }
    auto* M=D->Mode.Get();auto& Seen=C.Hits.FindOrAdd(P.HitGroup);TArray<ARogueEnemy*> Targets;
    auto Consider=[&](ARogueEnemy* E)
    {
        if(!IsValid(E)||E->bDead||P.ExcludedTarget==E||Seen.Contains(E)||Targets.Contains(E))return;
        const FVector At=E->GetActorLocation();bool Touch=false;float Fraction=0.f;
        if(P.bEndpointOnly||P.Path==EPath::Point)Touch=FVector::DistSquared2D(Position,At)<=FMath::Square(P.Radius+E->CollisionRadius);
        else if(P.Path==EPath::ExpandingRing||P.Path==EPath::ContractingRing)
        {const float Old=FVector::Dist2D(P.From,Before),New=FVector::Dist2D(P.From,Position),Distance=FVector::Dist2D(P.From,At);Touch=Distance>=FMath::Min(Old,New)-P.Radius-E->CollisionRadius&&Distance<=FMath::Max(Old,New)+P.Radius+E->CollisionRadius;}
        else Touch=ARogueProjectile::SegmentHitsCircle(Before,Position,At,P.Radius+E->CollisionRadius,Fraction);
        const FVector Contact=(P.Path==EPath::Point||P.Path==EPath::ExpandingRing||P.Path==EPath::ContractingRing)?P.From:FMath::Lerp(Before,Position,Fraction);
        if(Touch&&ARogueHero::HasClearMeleePath(M,Contact,At,4.f))Targets.Add(E);
    };
    if(P.bEndpointOnly)
    {
        // A reserved arc can only hit its own endpoint. Once hit, it remains
        // visible but needs no further crowd search during its animation.
        ARogueEnemy* E=P.Target.Get();
        if(IsValid(E)&&!E->bDead&&!Seen.Contains(E)&&M->Enemies.Contains(E))Consider(E);
    }
    else for(ARogueEnemy* E:M->Enemies)Consider(E);
    // One contact per target per real emission, independent of crowd density.
    // Multiple graphics for one ring/beam still share this same hit identity.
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
        Hit.Amount=C.Damage*P.ParentDamageRatio;Hit.BleedDPS=C.Bleed;Hit.bAllowEcho=C.bAllowEcho&&!P.bSecondary&&P.bCanEcho;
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
            const bool Outer=C.Branch==1?FVector::DistSquared2D(P.Anchor,At)>=FMath::Square(C.Radius*.5f):(P.Group<C.PulseCount*4&&P.Group%4>0);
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
        {TGuardValue<bool> Guard(D->bDispatching,true);E->TakeTypedHitFrom(Id==TEXT("Thornlash")?P.From:Position,Hit);}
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
        if(!E->bDead&&Ordinary&&!E->IsCausewayRooted()&&!E->IsIntactShieldRingMember()&&!E->IsIntactShieldPincerMember()&&(Id==TEXT("Undertow")||(Id==TEXT("TidalWave")&&Has(TEXT("Crest")))))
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
    // Road is a single persistent molten surface. Every capsule below still
    // delivers its independently earned attack; none spawns another Phoenix.
    if(C.Id==TEXT("CinderTrail")&&C.Branch==1)return;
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
    const float Fade=FMath::Clamp((1.f-Progress)*4.f,0.f,1.f);
    // Art runs on authored presentation time, not four poses squeezed into an
    // arbitrarily fast upgraded contact. Motion/delivery still use Progress.
    const float Pose=FMath::Clamp((C.Age-P.Start)*FramesPerSecond(Form)/4.f,0.f,1.f);
    if((C.Id==TEXT("Thunderbolt")||C.Id==TEXT("IonSparks"))&&P.Path==EPath::Point)
    {
        // A discharge is a compact electrical impact at its real victim, not
        // a giant horizontal projectile pasted over every overlapping wave.
        ARogueVFXSystem::SetPowerPersistent(D->Mode,P.Key,C.Id,Position,FVector2D(FMath::Clamp(P.Radius*.65f,36.f,60.f)),Direction,Active,1,.82f*Fade);
        return;
    }
    if(C.Id==TEXT("StoneWard")&&C.Branch==2&&P.Path==EPath::Point)
    {
        // Six permanent orbiting monoliths carry the branch silhouette. Its
        // extra real contacts fracture the ground without cloning that body.
        ARogueVFXSystem::SetPowerContourPersistent(D->Mode,P.Key,C.Id,Position,P.Radius,8.f,Active,Progress,.48f*Fade);
        return;
    }
    if(C.Id==TEXT("PestilentBloom")&&P.VisualSlot!=INDEX_NONE)
    {
        if(!Active&&C.Age<C.Duration)return;
        const FName PlantKey(*FString::Printf(TEXT("%s.Plant%d"),*C.Parts[0].Key.ToString(),P.VisualSlot));
        const FVector2D Size(FMath::Clamp(P.Radius*2.f,82.f,220.f));
        ARogueVFXSystem::SetAscensionPersistent(D->Mode,PlantKey,EForm::BloomWalker,Position,Size,Direction,C.Age<C.Duration,
            FMath::Fmod(C.Age*.9f,1.f),.62f*FMath::Clamp((C.Duration-C.Age)/.35f,0.f,1.f));
        return;
    }
    if((C.Id==TEXT("Retaliation")&&C.Branch==2)||(C.Id==TEXT("DivineReprisal")&&C.Branch==1))
    {
        // Preserve the independent thrust/orbit/launch paths while presenting
        // their promised blades, rather than miniature guardian bodies.
        if(P.Path==EPath::Orbit)Direction=FVector::CrossProduct(FVector::UpVector,Position-P.From).GetSafeNormal2D();
        const FVector2D BladeSize(FMath::Clamp(P.Radius*5.f,140.f,300.f),FMath::Clamp(P.Radius*.8f,18.f,40.f));
        ARogueVFXSystem::SetPowerPersistent(D->Mode,P.Key,C.Id,Position,BladeSize,Direction,Active,0,P.bHarmless?.72f:.9f);
        return;
    }
    if(C.Id==TEXT("SacredGround")&&C.Branch==2&&P.Path==EPath::Point)
    {
        // These impacts are upright columns, not attacking guardian poses.
        // Reuse the measured monolith silhouette and its unchanged coarse grid.
        // The hit occurs at release, so show the column grounded immediately;
        // its cracks and fragments settle during the existing impact lifetime.
        const bool Followup=P.Group>=200;
        const float Height=FMath::Clamp(P.Radius*(Followup?1.8f:2.8f),Followup?150.f:240.f,Followup?220.f:320.f);
        const float Settle=1.f+.06f*(1.f-Progress);
        const FVector2D PillarSize(Height*RogueAscensionArt::Aspect(EForm::Monolith)*.75f*Settle,Height*Settle);
        ARogueVFXSystem::SetAscensionPersistent(D->Mode,P.Key,EForm::Monolith,Position,PillarSize,Direction,Active,
            Followup?.5f+.5f*Pose:Pose,(Followup?.58f:.78f)*Fade);
        const FName ImpactKey(*FString::Printf(TEXT("%s.Impact"),*P.Key.ToString()));
        ARogueVFXSystem::SetPowerContourPersistent(D->Mode,ImpactKey,C.Id,Position,P.Radius,10.f,Active,Progress,.40f*Fade);
        return;
    }
    if(P.Path==EPath::ExpandingRing||P.Path==EPath::ContractingRing)
    {
        const float Reach=FVector::Dist2D(P.From,Position);
        const FName ContourKey(*FString::Printf(TEXT("%s.Contour"),*P.Key.ToString()));
        ARogueVFXSystem::SetPowerContourPersistent(D->Mode,ContourKey,C.Id,P.From,FMath::Max(4.f,Reach),P.Radius*.5f,Active,Progress,.70f*Fade);
        // A wave has one perimeter. Six small stone fragments carry its Earth
        // identity; repeating twelve full guardians/reapers obscured enemies.
        const bool Stone=Form==EForm::Boulder&&Custom&&!(C.Id==TEXT("StoneWard")&&C.Branch==2);
        for(int32 I=0;I<6;++I)
        {
            const FName Key(*FString::Printf(TEXT("%s.%d"),*P.Key.ToString(),I));const FVector Out=FVector::ForwardVector.RotateAngleAxis(I*60.f,FVector::UpVector);
            const FVector At=P.From+Out*Reach+FVector(0,0,P.Height);
            if(Stone)ARogueVFXSystem::SetAscensionPersistent(D->Mode,Key,Form,At,FVector2D(FMath::Clamp(P.Radius*1.8f,42.f,82.f)),Out,Active,Pose,.72f*Fade);
        }
        if(C.Id==TEXT("FuneralRites")&&C.Branch==1)
        {
            const FName PyreKey(*FString::Printf(TEXT("%s.Pyre"),*C.Parts[0].Key.ToString()));
            ARogueVFXSystem::SetAscensionPersistent(D->Mode,PyreKey,EForm::SpectralReaper,C.Origin,FVector2D(135.f,190.f),Direction,C.Age<C.Duration,
                FMath::Fmod(C.Age*.9f,1.f),.72f*FMath::Clamp((C.Duration-C.Age)/.25f,0.f,1.f));
        }
        return;
    }
    const FVector At=Position+FVector(0,0,(P.Path==EPath::Point?0.f:P.Height*FMath::Sin(Progress*PI)));
    if(P.bLink)
    {
        const FName LinkKey(*FString::Printf(TEXT("%s.Link"),*P.Key.ToString()));
        if(C.Id==TEXT("Thornlash"))
            ARogueVFXSystem::SetThornVine(D->Mode,LinkKey,P.SourceTarget.IsValid()?static_cast<AActor*>(P.SourceTarget.Get()):static_cast<AActor*>(D->Mode->Hero.Get()),P.Target.Get(),P.Radius*1.4f,FMath::Min(1.f,Progress*3.f),Progress*P.Duration,Active,P.Duration);
        else if(C.Id==TEXT("PestilentBloom"))
            ARogueVFXSystem::SetThornVineWorld(D->Mode,LinkKey,P.From,Position,P.Radius*1.4f,1.f,Progress*P.Duration,Active,P.Duration);
        else ARogueVFXSystem::SetPowerLinkPersistent(D->Mode,LinkKey,C.Id,P.From,Position,P.Radius*.7f,Active,.78f*Fade);
        if(P.Form==TEXT("TyphonDragon"))
        {
            const FName DragonKey(*FString::Printf(TEXT("%s.Dragon"),*C.Parts[0].Key.ToString()));
            if(Active||C.Age>=C.Duration)
                ARogueVFXSystem::SetAscensionPersistent(D->Mode,DragonKey,EForm::TyphonDragon,C.Origin+Direction*65.f,FVector2D(240.f,120.f),Direction,C.Age<C.Duration,
                    FMath::Fmod(C.Age*.9f,1.f),.86f*FMath::Clamp((C.Duration-C.Age)/.25f,0.f,1.f));
            return;
        }
        if(!Custom||P.bHarmless)return;
    }
    if(P.Form==TEXT("Phoenix")&&P.Path==EPath::Point)
    {
        // Phoenix identity belongs to the flight. Landing/aftershocks are low
        // fire impacts, rather than repeated full-size standing bird pictures.
        ARogueVFXSystem::SetMasteryPersistent(D->Mode,P.Key,TEXT("CinderTrail"),Position,FMath::Clamp(P.Radius*.5f,28.f,68.f),Direction,Active,Progress);
        const FName ImpactKey(*FString::Printf(TEXT("%s.Impact"),*P.Key.ToString()));
        ARogueVFXSystem::SetPowerContourPersistent(D->Mode,ImpactKey,C.Id,Position,P.Radius,12.f,Active,Progress,.55f*Fade);return;
    }
    if(C.Id==TEXT("PestilentBloom")&&P.Form.IsNone())
    {ARogueVFXSystem::SetPowerPersistent(D->Mode,P.Key,C.Id,At,FVector2D(58.f,36.f),Direction,Active,0,.72f*Fade);return;}
    // Enlarge the rendered canvas, never the authored sampling grid. Distinct
    // emissions animate their authored poses on their own attack clock.
    const float Maximum=P.Form==TEXT("SpiritBird")?(C.Branch==1?100.f:160.f):
        P.Form==TEXT("HydraVine")?115.f:P.Form==TEXT("Phoenix")?(C.Id==TEXT("CinderTrail")?100.f:210.f):
        P.Form==TEXT("Boulder")?170.f:P.Form==TEXT("SeaHorse")||P.Form==TEXT("WaterSerpent")?215.f:
        P.Form==TEXT("SpectralGuardian")?240.f:P.Form==TEXT("SpectralReaper")?210.f:250.f;
    const FVector2D Size(FMath::Clamp(P.Radius*2.5f,48.f,Maximum));
    if(Custom)ARogueVFXSystem::SetAscensionPersistent(D->Mode,P.Key,Form,At,Size,Direction,Active,Pose,.86f*Fade);
    else ARogueVFXSystem::SetPowerPersistent(D->Mode,P.Key,C.Id,At,Size,Direction,Active,0,.72f*Fade);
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
        if(D->Mode->Phase!=ERoguePhase::Playing)
        {
            if(D->Mode->Phase==ERoguePhase::Paused||D->Mode->Phase==ERoguePhase::ChoosingBoon)Casts.Add(MoveTemp(C));
            else {C.Age=C.Duration;for(const FPart& P:C.Parts)Visual(D,C,P,P.Position,1.f,false);}
            continue;
        }
        ActiveCast=&C;
        // Resolve storm contacts on an absolute cast-local grid so render
        // frames cannot reorder delayed cores, edges and satellites. Retain
        // every earned step; source cadence can be faster than this grid.
        constexpr double StormStep=1.0/60.0;
        const bool FixedStorm=C.Id==TEXT("StaticField");
        if(FixedStorm)C.StormTimeRemainder+=double(Dt);
        bool Retain=true;
        // Float caller deltas can straddle a boundary by a few nanoseconds.
        // Keep the tiny negative balance after rounding; never discard debt.
        while(!FixedStorm||C.StormTimeRemainder+1.e-7>=StormStep)
        {
            if(FixedStorm)C.StormTimeRemainder-=StormStep;
            const float OldAge=C.Age;
            C.Age=FixedStorm?float((FMath::RoundToInt(OldAge*60.f)+1)/60.0):OldAge+Dt;
            for(FPart& Stored:C.Parts)
            {
                if(C.Age<Stored.Start)continue;
                if(OldAge>Stored.Start+Stored.Duration){Visual(D,C,Stored,Stored.Position,1.f,false);continue;}
                const float T=FMath::Clamp((C.Age-Stored.Start)/Stored.Duration,0.f,1.f);
                const float OldT=FMath::Clamp((OldAge-Stored.Start)/Stored.Duration,0.f,1.f);
                if(Stored.bSeek&&(!Stored.Target.IsValid()||Stored.Target->bDead)&&!Stored.bReleased)
                {
                    auto Live=OrderedTargets(D->Mode.Get(),D->Mode->Hero->GetActorLocation(),Stored.SeekRange);
                    Live.Remove(Stored.ExcludedTarget.Get());
                    if(C.Id==TEXT("Thornlash")||C.Id==TEXT("BloodNova")||C.Id==TEXT("FrostNova"))
                    {
                        const auto* AlreadyHit=C.Hits.Find(Stored.HitGroup);
                        Live.RemoveAll([&](ARogueEnemy* E)
                        {
                            if(AlreadyHit&&AlreadyHit->Contains(E))return true;
                            for(const auto& Other:C.Parts)if(&Other!=&Stored&&Other.HitGroup==Stored.HitGroup&&Other.Target==E)return true;
                            return false;
                        });
                    }
                    if(!Live.IsEmpty())Stored.Target=Live[Stored.HitGroup%Live.Num()];
                }
                if(Stored.bLockOnRelease&&!Stored.bReleased)
                {
                    if(Stored.Target.IsValid()&&!Stored.Target->bDead)Stored.From=Stored.To=Stored.Target->GetActorLocation();
                    Stored.bReleased=true;Stored.Target.Reset();
                }
                FPart P=Stored;const FVector HeroOffset=D->Mode->Hero->GetActorLocation()-C.HeroStart;
                if(P.bFollowHero){P.From+=HeroOffset;P.To+=HeroOffset;}
                if(P.bReturn)P.To+=HeroOffset;
                if(P.SourceTarget.IsValid())P.From=P.SourceTarget->GetActorLocation();
                if(P.Target.IsValid()&&!P.Target->bDead&&(P.Path==EPath::Tracking||P.bLink||P.bSeek))
                {P.To=P.Target->GetActorLocation();if(P.Path==EPath::Point)P.From=P.To;}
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
                if((P.Path==EPath::Tracking||P.bSeek)&&OldAge>Stored.Start)Before=Stored.Position;
                if(P.Path==EPath::Beam)Before=P.From;
                if(P.Path!=EPath::ExpandingRing&&P.Path!=EPath::ContractingRing&&P.Path!=EPath::Orbit&&P.Path!=EPath::Spiral)
                    Next=ClearEndpoint(D->Mode.Get(),Before,Next,3.f);
                const FVector PreviousPosition=Stored.Position,PreviousHeroStart=C.HeroStart;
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
                    if(FixedStorm&&(D->Mode->Phase==ERoguePhase::Paused||D->Mode->Phase==ERoguePhase::ChoosingBoon))
                        Stored.Position=PreviousPosition+(C.HeroStart-PreviousHeroStart);
                }
                if(Generation!=ResetGeneration)break;
                Visual(D,C,P,Next,T,T<1.f);
                if(D->Mode->Phase!=ERoguePhase::Playing)break;
            }
            if(Generation!=ResetGeneration)break;
            if(D->Mode->Phase!=ERoguePhase::Playing)
            {
                if(D->Mode->Phase==ERoguePhase::Paused||D->Mode->Phase==ERoguePhase::ChoosingBoon)
                {
                    C.Age=OldAge;
                    // Replay the interrupted step after the choice. Hit sets keep
                    // already delivered contacts unique; the remaining debt survives.
                    if(FixedStorm)C.StormTimeRemainder+=StormStep;
                }
                else {Retain=false;C.Age=C.Duration;for(const FPart& P:C.Parts)Visual(D,C,P,P.Position,1.f,false);}
                break;
            }
            if(C.Age>=C.Duration)
            {
                ActiveCast=nullptr;Retain=false;
                if(D->Mode->Phase==ERoguePhase::Playing)Finish(D,C);
                for(const FPart& P:C.Parts)Visual(D,C,P,P.Position,1.f,false);
                break;
            }
            if(!FixedStorm)break;
        }
        ActiveCast=nullptr;
        if(Generation!=ResetGeneration)break;
        if(Retain)Casts.Add(MoveTemp(C));
    }
}

void FRoguePowerAscensionRuntime::TickPersistent(URogueDivinity* D,float Dt)
{
    const FVector Hero=D->Mode->Hero->GetActorLocation();
    for(const FName Id:{FName(TEXT("StoneWard")),FName(TEXT("CinderTrail"))})
    {
        const int32 Branch=D->GetAscensionBranch(Id);if(!Branch)continue;
        float& Clock=PersistentClocks.FindOrAdd(Id);Clock-=Dt;
        // Consume all earned emissions, including rates faster than the render
        // frame. Keep fractional debt; never silently discard upgraded attacks.
        while(Clock<=0.f&&D->Mode->Phase==ERoguePhase::Playing)
        {
            if(Id==TEXT("StoneWard"))
            {
                // Orbit speed already includes this power's tempo exactly once.
                Clock+=2.8f/(D->GetStoneWardOrbitSpeed()/112.5f);
                const float Damage=D->GetPowerBaseDamage(Id,(12.f+10.f*D->GetRank(Id))/22.f)*D->DamageScale()*D->PanDamageMultiplier();
                Begin(D,Id,Hero,Hero,100.f+10.f*D->GetValue(Id),Damage);
            }
            else if(!D->CinderPatches.IsEmpty())
            {const auto Profile=D->GetCinderTrailProfile();Clock+=Profile.TickInterval;Begin(D,Id,Hero,Hero,Profile.Radius,Profile.DamagePerTick,0.f,0.f,false,nullptr,true);}
            else {Clock=.1f;break;}
        }
    }
}

void FRoguePowerAscensionRuntime::Reset(URogueDivinity* D)
{
    ++ResetGeneration;
    // Shared presentation bodies survive short offensive parts, but discarded
    // casts must retire them immediately. This does not resolve any contacts.
    if(ActiveCast){ActiveCast->Age=ActiveCast->Duration;for(const FPart& P:ActiveCast->Parts)Visual(D,*ActiveCast,P,P.Position,1.f,false);}
    for(FCast& C:Casts){C.Age=C.Duration;for(const FPart& P:C.Parts)Visual(D,C,P,P.Position,1.f,false);}
    Casts.Reset();PersistentClocks.Reset();Sequence=0;DeliveredHitCount=CommittedCastCount=0;bResolving=false;ActiveCast=nullptr;
}
void FRoguePowerAscensionRuntime::ApplyWorldOffset(const FVector& Offset)
{
    const auto Rebase=[&](FCast& C){C.Origin+=Offset;C.End+=Offset;C.HeroStart+=Offset;for(FPart& P:C.Parts){P.From+=Offset;P.To+=Offset;P.Position+=Offset;P.Anchor+=Offset;}};
    for(FCast& C:Casts)Rebase(C);
    if(ActiveCast)Rebase(*ActiveCast);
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
