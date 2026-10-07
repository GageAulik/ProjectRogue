#include "RogueSummon.h"
#include "RogueAscensionDamage.h"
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

void ARogueSummon::SynchronizeAscensionNavigation()
{
    const int32 NewBranch=GetAscensionBranch();
    if(NewBranch!=KnownAscensionBranch)
    {
        // The transformation changes attack reach and travel. A route or rejected
        // prey cached before the choice must not strand the new body until expiry.
        KnownAscensionBranch=NewBranch;Route.Reset();UnreachableTarget.Reset();
        TargetRemaining=RouteRemaining=RejectRemaining=StuckRemaining=0.f;
        if(!Target.IsValid()||Target->bDead){Target.Reset();WindupRemaining=0.f;}
        AscensionVisualPrevious=GetActorLocation();
    }
}

void ARogueSummon::ClearAscension()
{
    ClearAscensionVisuals();AscensionVisualPrevious=GetActorLocation();
    KnownAscensionBranch=GetAscensionBranch();
    AscensionAttackCount=AscensionPhase=AscensionBranch=0;AscensionAge=AscensionDuration=AscensionAnimationAge=0.f;
    AscensionCapturedDamage=0.f;AscensionCapturedStatus=FRogueStatusPayload();
    AscensionHits.Reset();AscensionPieceHits.Reset();AscensionTargets.Reset();AscensionTargetActors.Reset();AscensionPiecePositions.Reset();AscensionEchoes.Reset();AscensionPrey.Reset();
    if(AscensionSprite)AscensionSprite->SetVisibility(false);
    if(Sprite)Sprite->SetVisibility(true);
}

FName ARogueSummon::AscensionVisualKey(int32 Index) const
{return FName(*FString::Printf(TEXT("EvolvedSummon.%u.%d"),GetUniqueID(),Index));}
void ARogueSummon::ClearAscensionVisuals()
{
    for(int32 I=0;I<16;++I)ARogueVFXSystem::SetAscensionPersistent(this,AscensionVisualKey(I),RogueAscensionArt::EForm::SpectralGuardian,
        GetActorLocation(),FVector2D(1),FVector::ForwardVector,false,0);
}

float ARogueSummon::AscensionCoverage() const
{
    const float Reference=Spec.SourceId==TEXT("OssuaryArchers")?520.f:Spec.SourceId==TEXT("GraveCaptain")?135.f:
        Spec.SourceId==TEXT("AlphaPack")?95.f:Spec.SourceId==TEXT("AsphodelLegion")?85.f:Spec.SourceId==TEXT("ShadesOfStyx")?100.f:85.f;
    return FMath::Max(.1f,Spec.AttackRange/Reference);
}

float ARogueSummon::AscensionRange() const
{
    const int32 Branch=GetAscensionBranch();if(!Branch)return Spec.AttackRange;
    if(Spec.SourceId==TEXT("OssuaryArchers"))return Spec.AttackRange;
    if(Spec.SourceId==TEXT("AsphodelLegion"))return Spec.AttackRange*(Branch==1?2.4f:3.5f);
    if(Spec.SourceId==TEXT("GraveCaptain"))return Spec.AttackRange*2.f;
    return Spec.AttackRange*3.5f;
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
    return RogueAscensionDamage::FromParent(Value);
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
        // This independent payload was converted at commitment. Bleed derived
        // from Damage below is already fractional and must not convert again.
        Hit.Status=AscensionCapturedStatus;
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
    if(!bSecondary&&Third&&(HasEvolution(TEXT("Cleave"))||HasEvolution(TEXT("VeteranCleave")))&&AscensionHits.Num()==1)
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

void ARogueSummon::SweepAscension(FVector Start,FVector End,float Radius,float Damage,int32 Piece)
{
    if(!Mode||Mode->Phase!=ERoguePhase::Playing)return;
    const auto Candidates=Mode->Enemies;
    auto& Hits=AscensionPieceHits.FindOrAdd(Piece);
    for(ARogueEnemy* Enemy:Candidates)
    {
        if(Mode->Phase!=ERoguePhase::Playing)break;
        if(!IsValid(Enemy)||Enemy->bDead||Hits.Contains(Enemy))continue;
        float Fraction=0.f;if(!ARogueProjectile::SegmentHitsCircle(Start,End,Enemy->GetActorLocation(),Radius+Enemy->CollisionRadius,Fraction))continue;
        const FVector Contact=FMath::Lerp(Start,End,Fraction);
        if(Spec.Kind!=ERogueSummonKind::Ghost&&(!ARogueHero::HasClearMeleePath(this,Contact,Enemy->GetActorLocation(),3.f)||
            !ARogueHero::HasClearMeleePath(this,Start,Contact,3.f)))continue;
        Hits.Add(Enemy);AscensionHits.Add(Enemy);ApplyAscensionHit(Enemy,Start,Damage);
    }
}

bool ARogueSummon::ReleaseAscensionAttack()
{
    const int32 Branch=GetAscensionBranch();if(!Branch)return false;
    // Two bites earn a mark; every third Moon Hunt attack spends its rush.
    if(Spec.SourceId==TEXT("AlphaPack")&&Branch==2&&(EvolutionAttackCount+1)%3!=0)return false;
    ++EvolutionAttackCount;++AscensionAttackCount;AscensionBranch=Branch;
    AscensionCapturedDamage=AscensionDamage();AscensionAge=0.f;AscensionPhase=1;AscensionHits.Reset();AscensionPieceHits.Reset();
    AscensionCapturedStatus=Spec.StatusPayload;
    AscensionCapturedStatus.DPS=RogueAscensionDamage::FromParent(Spec.StatusPayload.DPS);
    AscensionTargets.Reset();AscensionTargetActors.Reset();AscensionPiecePositions.Reset();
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
    AscensionDuration=FMath::Min(AscensionDuration,.7f)*FMath::Max(.000001f,Spec.AttackInterval);
    if(Spec.SourceId==TEXT("ShadesOfStyx")||Spec.SourceId==TEXT("OssuaryArchers"))
    {
        const int32 Count=Spec.SourceId==TEXT("ShadesOfStyx")?(Branch==1?3:5):(Branch==1?3:7);
        TArray<ARogueEnemy*> Available;if(IsValid(Enemy)&&!Enemy->bDead)Available.Add(Enemy);
        for(ARogueEnemy* Other:Mode->Enemies)
        {
            if(!IsValid(Other)||Other->bDead||Available.Contains(Other)||FVector::DistSquared2D(Other->GetActorLocation(),AscensionOrigin)>FMath::Square(AscensionRange()+80.f))continue;
            if(Spec.Kind!=ERogueSummonKind::Ghost&&!ARogueHero::HasClearMeleePath(this,AscensionOrigin,Other->GetActorLocation(),3.f))continue;
            Available.Add(Other);
        }
        for(int32 I=0;I<Count;++I)
        {
            ARogueEnemy* Pick=Available.IsEmpty()?nullptr:Available[I%Available.Num()];
            const FVector Point=Pick?Pick->GetActorLocation():AscensionDestination;
            AscensionTargets.Add(Point);AscensionTargetActors.Add(Pick);
            const FVector Side=FVector::CrossProduct(FVector::UpVector,Aim);
            AscensionPiecePositions.Add(AscensionOrigin+Side*((I-(Count-1)*.5f)*26.f*AscensionCoverage()));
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
    const float T=AscensionAge/FMath::Max(.000001f,AscensionDuration),OldT=Before/FMath::Max(.000001f,AscensionDuration);
    const FVector Aim=(AscensionDestination-AscensionOrigin).GetSafeNormal2D();
    const FVector Side=FVector::CrossProduct(FVector::UpVector,Aim);const float Damage=AscensionCapturedDamage;
    const FName Parent=Spec.SourceId;FVector Position=GetActorLocation();
    const auto Form=[&](int32 Key,RogueAscensionArt::EForm Art,FVector At,FVector2D Size)
    {ARogueVFXSystem::SetAscensionPersistent(this,AscensionVisualKey(Key),Art,At,Size,Aim,true,T);};
    const auto Effect=[&](int32 Key,FVector At,FVector2D Size,FVector Direction)
    {ARogueVFXSystem::SetPowerPersistent(this,AscensionVisualKey(Key),Parent,At,Size,Direction,true);};
    const float Coverage=AscensionCoverage();
    const auto Crossed=[&](float At){return T>=At&&OldT<At;};
    const auto Track=[&](int32 I)
    {
        if(!AscensionTargets.IsValidIndex(I))return AscensionDestination;
        auto* Enemy=AscensionTargetActors.IsValidIndex(I)?AscensionTargetActors[I].Get():nullptr;
        if(!IsValid(Enemy)||Enemy->bDead)
        {
            TSet<ARogueEnemy*> Reserved;
            for(int32 J=0;J<AscensionTargetActors.Num();++J)if(J!=I&&AscensionTargetActors[J].IsValid()&&!AscensionTargetActors[J]->bDead)Reserved.Add(AscensionTargetActors[J].Get());
            float Best=MAX_flt;
            for(ARogueEnemy* Candidate:Mode->Enemies)
            {
                if(!IsValid(Candidate)||Candidate->bDead||FVector::DistSquared2D(AscensionOrigin,Candidate->GetActorLocation())>FMath::Square(AscensionRange()+80.f))continue;
                if(Spec.Kind!=ERogueSummonKind::Ghost&&!ARogueHero::HasClearMeleePath(this,AscensionOrigin,Candidate->GetActorLocation(),3.f))continue;
                const float Score=FVector::DistSquared2D(AscensionTargets[I],Candidate->GetActorLocation())+(Reserved.Contains(Candidate)?10000000.f:0.f);
                if(Score<Best){Best=Score;Enemy=Candidate;}
            }
            if(AscensionTargetActors.IsValidIndex(I))AscensionTargetActors[I]=Enemy;
        }
        if(IsValid(Enemy)&&!Enemy->bDead)AscensionTargets[I]=Enemy->GetActorLocation();
        return AscensionTargets[I];
    };
    if(Parent==TEXT("AsphodelLegion")&&AscensionBranch==1)
    {
        // Three visible extension/recovery cycles, each with its own swept hit.
        for(int32 I=0;I<3;++I)
        {
            const float Begin=.12f+I*.27f,End=Begin+.21f;
            if(T<Begin||OldT>End)continue;
            const float Now=FMath::Clamp((T-Begin)/(End-Begin),0.f,1.f),PreviousStroke=FMath::Clamp((OldT-Begin)/(End-Begin),0.f,1.f);
            const FVector Offset=Side*((I-1)*18.f*Coverage);
            const FVector Tip=AscensionOrigin+Offset+Aim*AscensionRange()*Now;
            SweepAscension(AscensionOrigin+Offset+Aim*AscensionRange()*PreviousStroke,Tip,27.f*Coverage,Damage,I);
            Effect(I,(AscensionOrigin+Offset+Tip)*.5f,FVector2D(FVector::Dist2D(Tip,AscensionOrigin+Offset),36.f*Coverage),Aim);
        }
    }
    else if(Parent==TEXT("ShadesOfStyx")&&AscensionBranch==1)
    {
        for(int32 I=0;I<AscensionTargets.Num();++I)
        {
            const FVector Goal=Track(I),Last=AscensionPiecePositions[I];
            const FVector Heading=(Goal-Last).GetSafeNormal2D();
            const float Travel=(AscensionRange()+120.f*Coverage)*(AscensionAge-Before)/FMath::Max(.000001f,AscensionDuration);
            const FVector Tip=Last+Heading*FMath::Min(Travel,float(FVector::Dist2D(Last,Goal)));
            SweepAscension(Last,Tip,42.f*Coverage,Damage,I);AscensionPiecePositions[I]=Tip;
            ARogueVFXSystem::SetAscensionPersistent(this,AscensionVisualKey(I),RogueAscensionArt::EForm::LamentShade,Tip,FVector2D(110,95)*Coverage,Heading,true,T);
        }
    }
    else if(Parent==TEXT("ShadesOfStyx")&&AscensionBranch==2)
    {
        for(int32 I=0;I<AscensionTargets.Num();++I)
        {
            const FVector Goal=Track(I);
            const FVector Root=AscensionOrigin+Side*((I-2)*14.f*Coverage);
            Effect(I,(Root+Goal)*.5f,FVector2D(FVector::Dist2D(Root,Goal),16.f*Coverage),Goal-Root);
            for(int32 Pulse=0;Pulse<3;++Pulse)if(Crossed(.2f+Pulse*.22f))
                SweepAscension(Root,Goal,12.f*Coverage,Damage,I+Pulse*8);
            if(Crossed(.88f)){SweepAscension(Goal,Goal,65.f*Coverage,Damage,32+I);ARogueVFXSystem::PlayPower(this,Parent,Goal,65.f*Coverage);}
        }
        if(T>.8f)Position=FMath::Lerp(AscensionOrigin,AscensionDestination,FMath::Clamp((T-.8f)/.2f,0.f,1.f));
    }
    else if(Parent==TEXT("OssuaryArchers")&&AscensionBranch==1)
    {
        if(T>=.18f)for(int32 I=0;I<3;++I)
        {
            const FVector Root=AscensionOrigin+Side*((I-1)*32.f*Coverage);
            const FVector Heading=Aim.RotateAngleAxis((I-1)*4.f,FVector::UpVector);
            const float Reach=Spec.AttackRange+180.f*Coverage;
            const FVector Last=Root+Heading*Reach*FMath::Clamp((OldT-.18f)/.72f,0.f,1.f);
            const FVector Tip=Root+Heading*Reach*FMath::Clamp((T-.18f)/.72f,0.f,1.f);
            SweepAscension(Last,Tip,24.f*Coverage,Damage,I);
            Effect(I,Tip,FVector2D(100,32)*Coverage,Heading);
            if(Crossed(.9f)){SweepAscension(Tip,Tip,80.f*Coverage,Damage,8+I);ARogueVFXSystem::PlayPower(this,Parent,Tip,80.f*Coverage);}
        }
    }
    else if(Parent==TEXT("OssuaryArchers")&&AscensionBranch==2)
    {
        for(int32 I=0;I<AscensionTargets.Num();++I)
        {
            const float At=.42f+I*.08f;
            if(T<At*.55f)Track(I);
            const FVector Landing=AscensionTargets[I]+Side*((I%3-1)*28.f*Coverage);
            if(T<At)
            {
                const float Fly=FMath::Clamp(T/At,0.f,1.f);
                const FVector Arrow=FMath::Lerp(AscensionOrigin,Landing,Fly)+FVector(0,0,FMath::Sin(Fly*PI)*185.f);
                Effect(I,Arrow,FVector2D(80,28)*Coverage,Aim);
            }
            else ARogueVFXSystem::SetPowerPersistent(this,AscensionVisualKey(I),Parent,Landing,FVector2D(1),Aim,false);
            if(Crossed(At)){SweepAscension(Landing,Landing,72.f*Coverage,Damage,I);ARogueVFXSystem::PlayPower(this,Parent,Landing,72.f*Coverage);}
        }
    }
    else if(Parent==TEXT("GraveCaptain")&&AscensionBranch==1)
    {
        if(Crossed(.2f))for(ARogueEnemy* Enemy:Mode->Enemies)
            if(IsValid(Enemy)&&!Enemy->bDead&&ARogueHero::HasClearMeleePath(this,AscensionOrigin,Enemy->GetActorLocation(),3.f)&&ARogueEnemy::PointInCone(AscensionOrigin,Aim,Enemy->GetActorLocation(),AscensionRange()+Enemy->CollisionRadius,120.f))
                SweepAscension(Enemy->GetActorLocation(),Enemy->GetActorLocation(),1.f,Damage,0);
        const FVector Center=AscensionOrigin+Aim*Spec.AttackRange*.65f;
        if(Crossed(.5f)){SweepAscension(Center,Center,Spec.AttackRange*1.3f,Damage,1);ARogueVFXSystem::PlayPower(this,Parent,Center,Spec.AttackRange*1.3f);}
        if(T>=.58f)
        {
            const float Radius=Spec.AttackRange*(.5f+2.f*FMath::Clamp((T-.58f)/.42f,0.f,1.f));
            const float LastRadius=Spec.AttackRange*(.5f+2.f*FMath::Clamp((OldT-.58f)/.42f,0.f,1.f));
            for(int32 I=0;I<16;++I){const FVector Heading=FVector::ForwardVector.RotateAngleAxis(I*22.5f,FVector::UpVector);
                SweepAscension(Center+Heading*LastRadius,Center+Heading*Radius,35.f*Coverage,Damage,2);}
            Effect(0,Center,FVector2D(Radius*2.f,Radius*2.f),Aim);
        }
    }
    else if(Parent==TEXT("GraveCaptain")&&AscensionBranch==2)
    {
        if(Crossed(.16f))SweepAscension(AscensionOrigin,AscensionOrigin+Aim*Spec.AttackRange,60.f*Coverage,Damage,0);
        if(T>=.25f)for(int32 I=0;I<5;++I)
        {
            const FVector Root=AscensionOrigin+Side*((I-2)*48.f*Coverage);const float Reach=AscensionRange()+140.f*Coverage;
            const FVector P=Root+Aim*Reach*FMath::Clamp((T-.25f)/.75f,0.f,1.f);
            const FVector Last=Root+Aim*Reach*FMath::Clamp((OldT-.25f)/.75f,0.f,1.f);
            SweepAscension(Last,P,42.f*Coverage,Damage,1+I);Form(I,RogueAscensionArt::EForm::SpectralGuardian,P,FVector2D(90,115)*Coverage);
        }
    }
    else if(Parent==TEXT("SoulHarvest")&&AscensionBranch==2)
    {
        // Three scythe passes alternate through the same lane. Each pass is a
        // committed damaging movement, with recovery held on the far side.
        const float Reach=FVector::Dist2D(AscensionOrigin,AscensionDestination)+55.f*Coverage;
        const FVector Far=AscensionOrigin+Aim*Reach;
        for(int32 Pass=0;Pass<3;++Pass)
        {
            const float Begin=.06f+Pass*.3f,End=Begin+.25f;if(T<Begin||OldT>End)continue;
            const FVector A=Pass%2?Far:AscensionOrigin,B=Pass%2?AscensionOrigin:Far;
            const FVector Last=FMath::Lerp(A,B,FMath::Clamp((OldT-Begin)/(End-Begin),0.f,1.f));
            Position=FMath::Lerp(A,B,FMath::Clamp((T-Begin)/(End-Begin),0.f,1.f));
            SweepAscension(Last,Position,65.f*Coverage,Damage,Pass);
            Effect(Pass,Position,FVector2D(125,85)*Coverage,B-A);
        }
    }
    else
    {
        const bool Soul=Parent==TEXT("SoulHarvest"),Wolf=Parent==TEXT("AlphaPack");
        const float Begin=Soul?.1f:.2f;
        // Chase until the launch is committed; never teleport the landing to a
        // dead target or extend the finite action indefinitely.
        if(OldT<Begin&&Target.IsValid()&&!Target->bDead)
            AscensionDestination=AscensionOrigin+(Target->GetActorLocation()-AscensionOrigin).GetClampedToMaxSize2D(AscensionRange()+80.f);
        const float Travel=FMath::Clamp((T-Begin)/(1.f-Begin),0.f,1.f);
        Position=FMath::Lerp(AscensionOrigin,AscensionDestination+Aim*45.f*Coverage,Travel);
        if(Spec.Kind!=ERogueSummonKind::Ghost)Position=ARogueArena::ResolveMovement(GetActorLocation(),Position,20.f,this);
        // Every visible piece references one captured ordinary strike. No
        // phase divides or amplifies the fractional parent damage.
        if(T>=Begin)SweepAscension(AscensionPrevious,Position,(Soul?65.f:42.f)*Coverage,Damage,0);
        if(Soul)
        {
            for(int32 I=0;I<2;++I){const FVector Offset=Side*((I?1.f:-1.f)*65.f*Coverage);
                SweepAscension(AscensionPrevious+Offset,Position+Offset,40.f*Coverage,Damage,1+I);
                Form(I,RogueAscensionArt::EForm::SpectralReaper,Position+Offset,FVector2D(85,100)*Coverage);}
        }
        else if(Wolf&&AscensionBranch==1)
        {
            for(int32 Head=0;Head<3;++Head)if(Crossed(.48f+Head*.13f))
            {
                const FVector Bite=Position+Aim*Spec.AttackRange*.45f+Side*((Head-1)*22.f*Coverage);
                SweepAscension(Position,Bite,Spec.AttackRange*.6f,Damage,1+Head);
                ARogueVFXSystem::WolfBite(this,Bite,Aim,false);
            }
        }
        else if(Wolf&&AscensionBranch==2)
        {
            for(int32 I=0;I<2;++I){const FVector Offset=Side*((I?1.f:-1.f)*60.f*Coverage);
                SweepAscension(AscensionPrevious+Offset,Position+Offset,40.f*Coverage,Damage,1+I);
                Form(I,RogueAscensionArt::EForm::HadesWolf,Position+Offset,FVector2D(150,105)*Coverage);}
        }
        else if(!Soul&&!Wolf)
        {
            for(int32 I=0;I<2;++I){const FVector Offset=Side*((I?1.f:-1.f)*52.f*Coverage);
                SweepAscension(AscensionPrevious+Offset,Position+Offset,38.f*Coverage,Damage,1+I);
                Form(I,RogueAscensionArt::EForm::SpectralGuardian,Position+Offset,FVector2D(95,110)*Coverage);}
        }
        AscensionPrevious=Position;
        if(Crossed(.94f)&&!Soul)
        {SweepAscension(Position,Position,Spec.AttackRange*1.2f,Damage,7);ARogueVFXSystem::PlayPower(this,Parent,Position,Spec.AttackRange*1.2f);}
    }
    SetActorLocation(Position);
    if(T>=1.f)
    {
        AscensionPhase=0;AscensionHits.Reset();AscensionPieceHits.Reset();AscensionTargets.Reset();AscensionTargetActors.Reset();AscensionPiecePositions.Reset();ClearAscensionVisuals();
        // Captured movement invalidates the old route origin. Reacquire a dead
        // target immediately instead of waiting on a timer frozen during flight.
        Route.Reset();RouteRemaining=TargetRemaining=0.f;
        if(!Target.IsValid()||Target->bDead)Target.Reset();
    }
    return true;
}

void ARogueSummon::UpdateAscensionPresentation(float Dt)
{
    AscensionAnimationAge+=FMath::Max(0.f,Dt);
    const int32 Branch=GetAscensionBranch();if(!Branch||!bActive)return;
    using namespace RogueAscensionArt;EForm Form=EForm::SpectralGuardian;
    float Width=110.f,Height=115.f;
    if(Spec.SourceId==TEXT("ShadesOfStyx")){Form=EForm::LamentShade;Height=125.f;}
    else if(Spec.SourceId==TEXT("OssuaryArchers")){Form=EForm::BoneBallista;Width=145.f;Height=115.f;}
    else if(Spec.SourceId==TEXT("GraveCaptain")){Form=EForm::GraveColossus;Width=Branch==1?165.f:135.f;Height=Branch==1?170.f:145.f;}
    else if(Spec.SourceId==TEXT("SoulHarvest")){Form=Branch==1?EForm::SpectralSkiff:EForm::SpectralReaper;Width=Branch==1?150.f:100.f;Height=125.f;}
    else if(Spec.SourceId==TEXT("AlphaPack")){Form=EForm::HadesWolf;Width=135.f;Height=105.f;}
    const FVector Travel=GetActorLocation()-AscensionVisualPrevious;AscensionVisualPrevious=GetActorLocation();
    int32 Frame=AscensionPhase?FMath::Clamp(FMath::FloorToInt(4.f*AscensionAge/FMath::Max(.001f,AscensionDuration)),0,3):
        (Travel.SizeSquared2D()>1.f?FMath::FloorToInt(AscensionAnimationAge*7.f)%2:0);
    if(AscensionPhase)
    {
        const float T=AscensionAge/FMath::Max(.001f,AscensionDuration);
        if(Spec.SourceId==TEXT("AsphodelLegion"))Frame=Branch==1?(FMath::Fmod(FMath::Max(0.f,T-.12f),.27f)<.19f?2:1):(T<.2f?1:3);
        else if(Spec.SourceId==TEXT("AlphaPack"))Frame=T<.2f?2:3;
        else if(Spec.SourceId==TEXT("GraveCaptain"))Frame=Branch==2?3:(T<.2f?1:T<.32f?2:T<.5f?1:2);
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
