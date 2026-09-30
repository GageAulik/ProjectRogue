#include "RogueSummon.h"
#include "RogueGameMode.h"
#include "RogueDivinity.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueSummonDirector.h"
#include "RogueArena.h"
#include "RogueProjectile.h"
#include "RogueRunReport.h"
#include "RogueVFX.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWorldProjection.h"
#include "RogueAscensionArt.h"

int32 ARogueSummon::GetAscensionBranch() const
{return Mode&&Mode->Divinity?Mode->Divinity->GetAscensionBranch(Spec.SourceId):0;}

void ARogueSummon::ClearAscension()
{
    ClearAscensionVisuals();AscensionVisualPrevious=GetActorLocation();
    AscensionAttackCount=AscensionPhase=AscensionBranch=0;AscensionAge=AscensionDuration=AscensionAnimationAge=0.f;
    AscensionHits.Reset();AscensionTargets.Reset();AscensionEchoes.Reset();AscensionPrey.Reset();
    if(AscensionSprite)AscensionSprite->SetVisibility(false);
    if(Sprite)Sprite->SetVisibility(true);
}

FName ARogueSummon::AscensionVisualKey(int32 Index) const
{return FName(*FString::Printf(TEXT("EvolvedSummon.%u.%d"),GetUniqueID(),Index));}
void ARogueSummon::ClearAscensionVisuals()
{
    for(int32 I=0;I<8;++I)ARogueVFXSystem::SetAscensionPersistent(this,AscensionVisualKey(I),RogueAscensionArt::EForm::SpectralGuardian,
        GetActorLocation(),FVector2D(1),FVector::ForwardVector,false,0);
}

float ARogueSummon::AscensionRange() const
{
    const int32 Branch=GetAscensionBranch();if(!Branch)return Spec.AttackRange;
    if(Spec.SourceId==TEXT("OssuaryArchers"))return Spec.AttackRange;
    if(Spec.SourceId==TEXT("AsphodelLegion"))return Spec.AttackRange*(Branch==1?1.8f:2.6f);
    if(Spec.SourceId==TEXT("GraveCaptain"))return Spec.AttackRange*1.6f;
    return Spec.AttackRange*2.8f;
}

float ARogueSummon::AscensionDamage() const
{
    const bool Third=EvolutionAttackCount%3==0;float Value=Spec.Damage;
    if(Third&&HasEvolution(TEXT("CommandingBlow")))Value*=2.f;
    if(Health<MaxHealth*.5f&&HasEvolution(TEXT("LastStand")))Value*=1.6f;
    if(Mode->Hero&&HasEvolution(TEXT("ShieldWall"))&&FVector::DistSquared2D(GetActorLocation(),Mode->Hero->GetActorLocation())<=FMath::Square(240.f))Value*=1.15f;
    if(HasEvolution(TEXT("PackTactics"))&&Mode->Summons)
        for(ARogueSummon* Other:Mode->Summons->GetPool())if(IsValid(Other)&&Other!=this&&Other->IsActive()&&Other->GetKind()==ERogueSummonKind::AlphaWolf&&
            FVector::DistSquared2D(GetActorLocation(),Other->GetActorLocation())<=FMath::Square(150.f)){Value*=1.2f;break;}
    return Value;
}

void ARogueSummon::ApplyAscensionHit(ARogueEnemy* Enemy,FVector Origin,float Damage,bool bSecondary)
{
    if(!IsValid(Enemy)||Enemy->bDead||!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    const FName Source=URogueRunReport::SummonSource(Spec.SourceId);
    auto Hit=RogueDamage::LegacyHit(Damage,!Spec.bMagical,Source,true);
    Hit.Delivery|=ERogueDamageDelivery::Area;Hit.bAllowEquipmentProcs=false;
    if(Spec.bOverrideDamageType)Hit.Type=Spec.DamageType;
    const bool Third=EvolutionAttackCount%3==0;
    const bool Echo=!bSecondary&&Mode->Hero&&(Mode->Hero->Stats.bSummonAttackEcho||
        (Third&&(HasEvolution(TEXT("Crossfire"))||HasEvolution(TEXT("HauntingEcho"))||HasEvolution(TEXT("HarvestEcho")))));
    Hit.bEchoWillFollow=Echo;Hit.bAllowEcho=false;Hit.bAllowStatus=!bSecondary;
    if(!bSecondary)
    {
        Hit.Status=Spec.StatusPayload;
        if(HasEvolution(TEXT("SoulRend")))Hit.BleedDPS=Damage*.2f;
        if(HasEvolution(TEXT("BarbedArrow")))Hit.BleedDPS=Damage*.25f;
        if(Spec.Kind==ERogueSummonKind::Ghost)
        {
            Enemy->ApplyHex(3.f,0.f);
            if(Mode->Divinity)Mode->Divinity->MarkEvolutionTarget(TEXT("Summon"),Enemy,3.f,HasEvolution(TEXT("Haunting"))?.2f:.1f);
        }
        const bool StrongSlow=HasEvolution(TEXT("CrushingBlow"))||HasEvolution(TEXT("GraveChill"));
        if(StrongSlow||HasEvolution(TEXT("SoulChill"))||HasEvolution(TEXT("Hamstring")))
        {
            Enemy->ApplySlow((StrongSlow?.3f:.25f)*(ARogueEnemy::IsMajorBossKind(Enemy->Kind)?.35f:ARogueEnemy::IsEliteKind(Enemy->Kind)?.6f:1.f),StrongSlow?1.5f:1.f);
            if(Mode->Divinity)Mode->Divinity->MarkEvolutionTarget(Source,Enemy,StrongSlow?1.5f:1.f,HasEvolution(TEXT("Hamstring"))?.1f:.2f);
        }
    }
    Enemy->TakeTypedHitFrom(Origin,Hit);
    if(Echo&&!Enemy->bDead)
    {
        FAscensionEcho E;E.Target=Enemy;E.Origin=Origin;E.Damage=Damage*Mode->Hero->Stats.GetEchoDamageMultiplier();AscensionEchoes.Add(E);
    }
    // Retain Legion Cleave as one first-contact splash on every third attack.
    if(!bSecondary&&Third&&HasEvolution(TEXT("Cleave"))&&AscensionHits.Num()==1)
    {
        int32 Count=0;
        for(ARogueEnemy* Other:Mode->Enemies)
        {
            if(!IsValid(Other)||Other->bDead||Other==Enemy||AscensionHits.Contains(Other)||FVector::DistSquared2D(Enemy->GetActorLocation(),Other->GetActorLocation())>FMath::Square(80.f+Other->CollisionRadius)||
                !ARogueHero::HasClearMeleePath(this,Enemy->GetActorLocation(),Other->GetActorLocation(),3.f))continue;
            AscensionHits.Add(Other);ApplyAscensionHit(Other,Enemy->GetActorLocation(),Damage*.9f,true);if(++Count==2)break;
        }
    }
}

void ARogueSummon::SweepAscension(FVector Start,FVector End,float Radius,float Damage)
{
    if(!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    const auto Candidates=Mode->Enemies;
    for(ARogueEnemy* Enemy:Candidates)
    {
        if(Mode->Phase!=ERoguePhase::Playing)break;
        if(!IsValid(Enemy)||Enemy->bDead||AscensionHits.Contains(Enemy))continue;
        float Fraction=0.f;if(!ARogueProjectile::SegmentHitsCircle(Start,End,Enemy->GetActorLocation(),Radius+Enemy->CollisionRadius,Fraction))continue;
        const FVector Contact=FMath::Lerp(Start,End,Fraction);
        if(Spec.Kind!=ERogueSummonKind::Ghost&&(!ARogueHero::HasClearMeleePath(this,Contact,Enemy->GetActorLocation(),3.f)||
            !ARogueHero::HasClearMeleePath(this,Start,Contact,3.f)))continue;
        AscensionHits.Add(Enemy);ApplyAscensionHit(Enemy,Start,Damage);
    }
}

bool ARogueSummon::ReleaseAscensionAttack()
{
    const int32 Branch=GetAscensionBranch();if(!Branch)return false;
    // Two bites earn a mark; every third Moon Hunt attack spends its rush.
    if(Spec.SourceId==TEXT("AlphaPack")&&Branch==2&&(EvolutionAttackCount+1)%3!=0)return false;
    ++EvolutionAttackCount;++AscensionAttackCount;AscensionBranch=Branch;
    AscensionCapturedDamage=AscensionDamage();AscensionAge=0.f;AscensionPhase=1;AscensionHits.Reset();AscensionTargets.Reset();
    AscensionOrigin=AscensionPrevious=GetActorLocation();
    const FVector Aim=AttackAim.IsNearlyZero()?FVector::ForwardVector:AttackAim;
    ARogueEnemy* Enemy=Target.Get();
    if(Spec.SourceId==TEXT("AlphaPack")&&Branch==2)
    {
        // Prefer a marked enemy not already reserved by a rushing packmate.
        TSet<ARogueEnemy*> Reserved;TArray<ARogueEnemy*> Marked;
        if(Mode->Summons)for(ARogueSummon* Ally:Mode->Summons->GetPool())
            if(IsValid(Ally)&&Ally->IsActive()&&Ally->Spec.SourceId==Spec.SourceId)
            {
                if(Ally!=this&&Ally->AscensionPhase&&Ally->Target.IsValid())Reserved.Add(Ally->Target.Get());
                if(Ally->AscensionPrey.IsValid()&&!Ally->AscensionPrey->bDead)Marked.AddUnique(Ally->AscensionPrey.Get());
            }
        if(AscensionPrey.IsValid()&&!AscensionPrey->bDead)Marked.Insert(AscensionPrey.Get(),0);
        for(ARogueEnemy* Prey:Marked)if(!Reserved.Contains(Prey)&&FVector::DistSquared2D(GetActorLocation(),Prey->GetActorLocation())<=FMath::Square(AscensionRange()+80.f))
            {Enemy=Prey;break;}
        Target=Enemy;
    }
    AscensionDestination=IsValid(Enemy)&&!Enemy->bDead?Enemy->GetActorLocation():AscensionOrigin+Aim*AscensionRange();
    AscensionDestination=AscensionOrigin+(AscensionDestination-AscensionOrigin).GetClampedToMaxSize2D(AscensionRange()+80.f);
    AscensionDuration=.65f;
    if(Spec.SourceId==TEXT("AsphodelLegion")){AscensionDuration=Branch==1?.38f:.5f;}
    else if(Spec.SourceId==TEXT("ShadesOfStyx")){AscensionDuration=Branch==1?.7f:.6f;}
    else if(Spec.SourceId==TEXT("OssuaryArchers")){AscensionDuration=Branch==1?.65f:.85f;}
    else if(Spec.SourceId==TEXT("GraveCaptain")){AscensionDuration=Branch==1?.7f:.8f;}
    else if(Spec.SourceId==TEXT("SoulHarvest")){AscensionDuration=Branch==1?.85f:.42f;}
    else if(Spec.SourceId==TEXT("AlphaPack")){AscensionDuration=Branch==1?.52f:.38f;}
    // Attack-rate investments shorten the complete committed motion as well.
    AscensionDuration*=FMath::Clamp(Spec.AttackInterval, .15f,1.5f);
    if((Spec.SourceId==TEXT("ShadesOfStyx")&&Branch==2)||(Spec.SourceId==TEXT("OssuaryArchers")&&Branch==2))
    {
        if(IsValid(Enemy))AscensionTargets.Add(Enemy->GetActorLocation());
        for(ARogueEnemy* Other:Mode->Enemies)
        {
            if(AscensionTargets.Num()>=3)break;
            if(!IsValid(Other)||Other->bDead||Other==Enemy||FVector::DistSquared2D(Other->GetActorLocation(),AscensionDestination)>FMath::Square(200.f))continue;
            AscensionTargets.Add(Other->GetActorLocation());
        }
    }
    AttackRemaining=FMath::Max(AttackRemaining,AscensionDuration);
    if(Spec.SourceId==TEXT("AsphodelLegion")&&Branch==1&&Mode->Summons)
        for(ARogueSummon* Ally:Mode->Summons->GetPool())
            if(IsValid(Ally)&&Ally!=this&&Ally->IsActive()&&Ally->Spec.SourceId==Spec.SourceId&&Ally->SlotIndex/3==SlotIndex/3&&
                Ally->AscensionPhase==0&&Ally->AttackRemaining<=.22f&&Ally->Target.IsValid()&&
                FVector::DistSquared2D(Ally->GetActorLocation(),GetActorLocation())<=FMath::Square(240.f))
            {
                Ally->AttackAim=Aim;Ally->WindupRemaining=0.f;Ally->AttackRemaining=Ally->Spec.AttackInterval;
                Ally->ReleaseAscensionAttack();
            }
    return true;
}

bool ARogueSummon::TickAscension(float Dt)
{
    // Captured Echoes are damage only and cannot launch another transformation.
    for(int32 I=AscensionEchoes.Num()-1;I>=0;--I)
    {
        auto& E=AscensionEchoes[I];E.Remaining-=Dt;if(E.Remaining>0.f)continue;
        if(auto* Enemy=E.Target.Get();IsValid(Enemy)&&!Enemy->bDead)
        {
            auto Hit=RogueDamage::LegacyHit(E.Damage,!Spec.bMagical,URogueRunReport::SummonSource(Spec.SourceId),true);
            Hit.bIsEcho=true;Hit.bAllowEcho=Hit.bAllowStatus=Hit.bAllowEquipmentProcs=false;
            if(Spec.bOverrideDamageType)Hit.Type=Spec.DamageType;Enemy->TakeTypedHitFrom(E.Origin,Hit);
        }
        AscensionEchoes.RemoveAt(I);
    }
    if(!AscensionPhase)return false;
    const float Before=AscensionAge;AscensionAge=FMath::Min(AscensionDuration,AscensionAge+FMath::Max(0.f,Dt));
    const float T=AscensionAge/FMath::Max(.001f,AscensionDuration),OldT=Before/FMath::Max(.001f,AscensionDuration);
    const FVector Aim=(AscensionDestination-AscensionOrigin).GetSafeNormal2D();
    const FVector Side=FVector::CrossProduct(FVector::UpVector,Aim);const float Damage=AscensionCapturedDamage;
    const FName Parent=Spec.SourceId;FVector Position=GetActorLocation();
    const auto Form=[&](int32 Key,RogueAscensionArt::EForm Art,FVector At,FVector2D Size)
    {ARogueVFXSystem::SetAscensionPersistent(this,AscensionVisualKey(Key),Art,At,Size,Aim,true,T);};
    const auto Effect=[&](int32 Key,FVector At,FVector2D Size,FVector Direction)
    {ARogueVFXSystem::SetPowerPersistent(this,AscensionVisualKey(Key),Parent,At,Size,Direction,true);};
    if(Parent==TEXT("AsphodelLegion")&&AscensionBranch==1)
    {
        const float Reach=AscensionRange();
        if(T>=.35f){const float F=FMath::Clamp((T-.35f)/.65f,0.f,1.f);const FVector Tip=AscensionOrigin+Aim*Reach*F;
            SweepAscension(AscensionPrevious,Tip,23.f,Damage*1.4f);AscensionPrevious=Tip;
            Effect(0,(AscensionOrigin+Tip)*.5f,FVector2D(FVector::Dist2D(Tip,AscensionOrigin),30),Aim);}
    }
    else if(Parent==TEXT("ShadesOfStyx")&&AscensionBranch==1)
    {
        const FVector Tip=AscensionOrigin+Aim*(AscensionRange()+100.f)*T;
        SweepAscension(AscensionPrevious,Tip,55.f,Damage*1.35f);AscensionPrevious=Tip;
        Effect(0,Tip,FVector2D(110,70),Aim);
    }
    else if(Parent==TEXT("ShadesOfStyx")&&AscensionBranch==2)
    {
        if(T<.65f)for(int32 I=0;I<AscensionTargets.Num();++I)
            Effect(I,(AscensionOrigin+AscensionTargets[I])*.5f,FVector2D(FVector::Dist2D(AscensionOrigin,AscensionTargets[I]),14.f),AscensionTargets[I]-AscensionOrigin);
        else ClearAscensionVisuals();
        if(T>=.65f&&OldT<.65f)for(const FVector& P:AscensionTargets)SweepAscension(P,P,55.f,Damage*1.25f);
        if(T>.65f)Position=FMath::Lerp(AscensionOrigin,AscensionDestination,FMath::Clamp((T-.65f)/.35f,0.f,1.f));
    }
    else if(Parent==TEXT("OssuaryArchers")&&AscensionBranch==1)
    {
        if(T>=.22f){const FVector Tip=AscensionOrigin+Aim*(Spec.AttackRange+150.f)*FMath::Clamp((T-.22f)/.78f,0.f,1.f);
            SweepAscension(AscensionPrevious,Tip,18.f,Damage*1.5f);AscensionPrevious=Tip;
            Effect(0,Tip,FVector2D(74,24),Aim);}
    }
    else if(Parent==TEXT("OssuaryArchers")&&AscensionBranch==2)
    {
        for(int32 I=0;I<AscensionTargets.Num();++I)
        {
            const float At=.55f+I*.15f;
            if(T<At)
            {
                const float Fly=FMath::Clamp(T/At,0.f,1.f);
                const FVector Arrow=FMath::Lerp(AscensionOrigin,AscensionTargets[I],Fly)+FVector(0,0,FMath::Sin(Fly*PI)*165.f);
                Effect(I,Arrow,FVector2D(62,24),Aim);
            }
            else ARogueVFXSystem::SetPowerPersistent(this,AscensionVisualKey(I),Parent,AscensionTargets[I],FVector2D(1),Aim,false);
            if(T>=At&&OldT<At){SweepAscension(AscensionTargets[I],AscensionTargets[I],70.f,Damage*1.4f);ARogueVFXSystem::PlayPower(this,TEXT("OssuaryArchers"),AscensionTargets[I],70.f);}
        }
    }
    else if(Parent==TEXT("GraveCaptain")&&AscensionBranch==1)
    {
        if(T>=.25f&&OldT<.25f)for(ARogueEnemy* Enemy:Mode->Enemies)
            if(IsValid(Enemy)&&!Enemy->bDead&&ARogueHero::HasClearMeleePath(this,AscensionOrigin,Enemy->GetActorLocation(),3.f)&&ARogueEnemy::PointInCone(AscensionOrigin,Aim,Enemy->GetActorLocation(),AscensionRange()+Enemy->CollisionRadius,100.f))
                SweepAscension(Enemy->GetActorLocation(),Enemy->GetActorLocation(),1.f,Damage*1.05f);
        if(T>=.75f&&OldT<.75f){AscensionHits.Reset();const FVector P=AscensionOrigin+Aim*Spec.AttackRange;
            SweepAscension(P,P,Spec.AttackRange,Damage*.6f);ARogueVFXSystem::PlayPower(this,TEXT("GraveCaptain"),P,Spec.AttackRange);}
    }
    else if(Parent==TEXT("GraveCaptain")&&AscensionBranch==2)
    {
        if(T>=.2f&&OldT<.2f)SweepAscension(AscensionOrigin,AscensionOrigin+Aim*Spec.AttackRange,50.f,Damage*.85f);
        if(T>=.3f)
        {
            if(OldT<.3f)AscensionHits.Reset();
            for(int32 I=-1;I<=1;++I){const FVector A=AscensionOrigin+Side*(I*65.f);const FVector P=A+Aim*280.f*FMath::Clamp((T-.3f)/.7f,0.f,1.f);
                const FVector Last=A+Aim*280.f*FMath::Clamp((OldT-.3f)/.7f,0.f,1.f);SweepAscension(Last,P,35.f,Damage*.7f);Form(I+1,RogueAscensionArt::EForm::SpectralGuardian,P,FVector2D(80,105));}
        }
    }
    else
    {
        // Committed hoplite charge, ferryman passage, reaper pass or wolf pounce.
        const float Begin=Parent==TEXT("SoulHarvest")?.1f:.2f;
        const float Travel=FMath::Clamp((T-Begin)/(1.f-Begin),0.f,1.f);
        Position=FMath::Lerp(AscensionOrigin,AscensionDestination+Aim*35.f,Travel);
        if(Spec.Kind!=ERogueSummonKind::Ghost)Position=ARogueArena::ResolveMovement(GetActorLocation(),Position,20.f,this);
        const float Width=Parent==TEXT("SoulHarvest")?(AscensionBranch==1?55.f:35.f):35.f;
        if(T>=Begin)SweepAscension(AscensionPrevious,Position,Width,Damage*(Parent==TEXT("SoulHarvest")?1.5f:1.2f));
        AscensionPrevious=Position;
        if(T>=.9f&&OldT<.9f&&Parent!=TEXT("SoulHarvest"))
        {AscensionHits.Reset();SweepAscension(Position,Position,Spec.AttackRange*.9f,Damage*.4f);}
    }
    SetActorLocation(Position);
    if(T>=1.f){AscensionPhase=0;AscensionHits.Reset();AscensionTargets.Reset();ClearAscensionVisuals();}
    return true;
}

void ARogueSummon::UpdateAscensionPresentation(float Dt)
{
    AscensionAnimationAge+=FMath::Max(0.f,Dt);
    const int32 Branch=GetAscensionBranch();if(!Branch||!bActive)return;
    using namespace RogueAscensionArt;EForm Form=EForm::SpectralGuardian;
    float Width=100.f,Height=105.f;
    if(Spec.SourceId==TEXT("ShadesOfStyx")){Form=EForm::LamentShade;Height=110.f;}
    else if(Spec.SourceId==TEXT("OssuaryArchers")){Form=EForm::BoneBallista;Width=110.f;Height=95.f;}
    else if(Spec.SourceId==TEXT("GraveCaptain")){Form=EForm::GraveColossus;Width=Branch==1?140.f:115.f;Height=Branch==1?150.f:130.f;}
    else if(Spec.SourceId==TEXT("SoulHarvest")){Form=Branch==1?EForm::SpectralSkiff:EForm::SpectralReaper;Width=Branch==1?150.f:100.f;Height=110.f;}
    else if(Spec.SourceId==TEXT("AlphaPack")){Form=EForm::HadesWolf;Width=135.f;Height=105.f;}
    const FVector Travel=GetActorLocation()-AscensionVisualPrevious;AscensionVisualPrevious=GetActorLocation();
    int32 Frame=AscensionPhase?FMath::Clamp(FMath::FloorToInt(4.f*AscensionAge/FMath::Max(.001f,AscensionDuration)),0,3):
        (Travel.SizeSquared2D()>1.f?FMath::FloorToInt(AscensionAnimationAge*7.f)%2:0);
    if(AscensionPhase)
    {
        const float T=AscensionAge/FMath::Max(.001f,AscensionDuration);
        if(Spec.SourceId==TEXT("AsphodelLegion"))Frame=Branch==1?(T<.35f?1:2):(T<.2f?1:3);
        else if(Spec.SourceId==TEXT("AlphaPack"))Frame=T<.2f?2:3;
        else if(Spec.SourceId==TEXT("GraveCaptain"))Frame=Branch==2?3:(T<.25f?1:T<.5f?2:T<.75f?1:2);
        else if(Spec.SourceId==TEXT("OssuaryArchers"))Frame=T<.22f?1:T<.65f?2:3;
    }
    // Preserve actor height when a later pose contains a long spear or wail.
    // All four poses retain the same padded canvas and grounded anchor.
    Width=FMath::Max(Width,Height*Aspect(Form));
    const FVector2D Size=Configure(AscensionSprite,Form,Width,Height,Frame);if(Size.IsNearlyZero())return;
    Sprite->SetVisibility(false);AscensionSprite->SetVisibility(true);
    const FVector Facing=AscensionPhase?AttackAim:(Travel.IsNearlyZero()?AttackAim:Travel);
    const bool Mirror=ARogueVFXSystem::ProjectDirection(Facing).X<0.f;
    AscensionSprite->SetWorldRotation(URogueArtSpriteComponent::BillboardRotation());
    AscensionSprite->SetWorldScale3D(FVector((Mirror?-1.f:1.f)*Size.X/100.f,Size.Y/100.f,1));
    float Elevation=8.f;
    if(AscensionPhase&&Spec.SourceId==TEXT("AlphaPack"))Elevation+=FMath::Sin(PI*FMath::Clamp(AscensionAge/FMath::Max(.001f,AscensionDuration),0.f,1.f))*28.f;
    AscensionSprite->SetWorldLocation(GetActorLocation()+URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,Region(Form,Frame).Anchor)+FVector(0,0,Elevation));
}
