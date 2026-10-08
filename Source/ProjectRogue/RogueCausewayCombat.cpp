#include "RogueCausewayCombat.h"
#include "RogueBossHealthBalance.h"
#include "RogueEnemy.h"
#include "RogueCausewayArt.h"
#include "RogueCausewayCorpses.h"
#include "RogueDunesBolt.h"
#include "RogueGameMode.h"
#include "RogueExpedition.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWarningSigil.h"
#include "RogueWorldProjection.h"
#include "Engine/RendererSettings.h"

namespace RogueCausewayCombat
{
FName Name(int32 Kind)
{
    static const FName Names[]={TEXT("OathboundHoplite"),TEXT("SepulchralArbalist"),TEXT("WingedKeres"),TEXT("MourningIdol"),
        TEXT("ChainBearer"),TEXT("FuneraryColossus"),TEXT("GorgonSeer"),TEXT("PhalanxMarshal"),TEXT("GraveCantor"),
        TEXT("ErinysExecutioner"),TEXT("GatebreakerTitan"),TEXT("EclipseHierophant"),TEXT("OathbreakerCaptain"),
        TEXT("FuneralCharioteer"),TEXT("GorgonOracle"),TEXT("CerberanGatekeeper"),TEXT("Aeacus")};
    return Kind>=FirstKind&&Kind<=LastKind?Names[Kind-FirstKind]:NAME_None;
}
FRogueEnemySpec Archetype(int32 Kind)
{
    struct FStats {float Life,Speed,Damage,Radius,Width;const TCHAR* Fallback;};
    static const FStats Stats[]={
        {72,135,12,29,84,TEXT("Shield")},{50,115,11,25,78,TEXT("Archer")},{42,200,10,24,82,TEXT("Harpy")},
        {78,125,13,29,90,TEXT("Spirit")},{85,125,13,30,92,TEXT("Shade")},{155,85,18,42,120,TEXT("Minotaur")},
        {115,115,15,29,90,TEXT("Gorgon")},{150,140,16,32,98,TEXT("Shield")},{125,90,14,30,96,TEXT("Oracle")},
        {185,185,18,31,100,TEXT("Harpy")},{270,85,22,48,142,TEXT("Minotaur")},{200,100,19,32,106,TEXT("Oracle")},
        {1800,140,22,43,145,TEXT("Shield")},{2100,165,24,50,160,TEXT("Beast")},
        {1700,100,22,40,138,TEXT("Gorgon")},{2300,115,25,52,172,TEXT("Hound")},{RogueBossHealthBalance::AeacusBaseHealth,90,30,62,220,TEXT("Warden")}};
    FRogueEnemySpec Spec;if(Kind<FirstKind||Kind>LastKind)return Spec;
    const auto& S=Stats[Kind-FirstKind];Spec.BaseHealth=S.Life;Spec.MoveSpeed=S.Speed;Spec.ContactDamage=S.Damage;
    Spec.Radius=S.Radius;Spec.SpriteWidth=S.Width;Spec.SpriteName=S.Fallback;
    // Fallback sprites are only diagnostic until the separate authored sheet is bound.
    Spec.AnimationProfileId=Spec.SpriteName;Spec.PhysicalResistance=Kind==ARogueEnemy::FuneraryColossusKind||Kind==ARogueEnemy::GatebreakerTitanKind?.12f:0.f;
    return Spec;
}
bool Contains(const FRogueCausewayFootprint& F,const FVector& P)
{
    const float D=FVector::DistSquared2D(P,F.A);
    if(F.Shape==ERogueCausewayShape::Circle)return D<=FMath::Square(F.Radius);
    if(F.Shape==ERogueCausewayShape::Ring)return D<=FMath::Square(F.Radius)&&D>=FMath::Square(F.InnerRadius);
    if(F.Shape==ERogueCausewayShape::Cone)return ARogueEnemy::PointInCone(F.A,F.B,P,F.Radius,F.HalfAngle);
    if(F.Shape==ERogueCausewayShape::Capsule)return FMath::PointDistToSegmentSquared(FVector(P.X,P.Y,0),FVector(F.A.X,F.A.Y,0),FVector(F.B.X,F.B.Y,0))<=FMath::Square(F.Radius);
    const FVector Aim=(F.B-F.A).GetSafeNormal2D(),Offset=P-F.A;const float Along=FVector::DotProduct(Offset,Aim);
    return Along>=0.f&&Along<=FVector::Dist2D(F.A,F.B)&&FMath::Abs(Offset.X*Aim.Y-Offset.Y*Aim.X)<=F.Radius;
}
}

void ARogueEnemy::InitializeCauseway(float Difficulty)
{
    for(auto& Add:CausewayAdds)if(Add.IsValid())Add->Destroy();
    CancelCausewayAttack();CausewayPhase=1;CausewayPattern=CausewayStep=CausewaySummonCount=0;bCausewayPhaseComplete=bCausewaySummoned=false;
    CausewayVisualAge=CausewayDeathAge=0.f;CausewayDifficulty=Difficulty;LastCausewayPose=INDEX_NONE;bCausewayHasArt=false;
    CausewayOrigin=CausewayEnd=CausewayPreviousVisualLocation=GetActorLocation();CausewayAdds.Reset();
    CausewayConstructRole=0;CausewayConstructLife=0.f;CausewayConstructOwner.Reset();CausewayTetherAnchor.Reset();
    bCausewayResurrected=bCausewayResurrectionUsed=false;CausewayResurrectionKind=INDEX_NONE;CausewayGazeExposure.Reset();
    if(!IsCausewayKind(Kind)){if(CausewayArt)CausewayArt->SetVisibility(false);return;}
    BaseTint=FLinearColor::White;Sprite->SetTint(BaseTint);
    if(!CausewayArt){CausewayArt=NewObject<URogueArtSpriteComponent>(this);CausewayArt->SetupAttachment(RootComponent);CausewayArt->RegisterComponent();}
    CausewayArtSize=RogueCausewayArt::Configure(CausewayArt,GetCausewayArtName(),
        RogueCausewayArt::EnemyStandingHeight(GetCausewayArtName(),Sprite->GetSpriteHeight()));
    bCausewayHasArt=!CausewayArtSize.IsNearlyZero();CausewayArt->SetVisibility(bCausewayHasArt);Sprite->SetVisibility(!bCausewayHasArt);
    if(Kind==AeacusKind)CausewayRecoveryRemaining=AttackCountdown=2.f;
    UpdateCausewayArt(0.f);
}

bool ARogueEnemy::IsCausewayGuardRaised() const
{
    return !bDead&&(Kind==OathboundHopliteKind||Kind==PhalanxMarshalKind||Kind==OathbreakerCaptainKind)&&
        CausewayRecoveryRemaining<=0.f&&CausewayActiveRemaining<=0.f;
}
float ARogueEnemy::GetCausewayPhaseDamageFloor() const
{
    if(Kind!=AeacusKind)return 0.f;
    if(CausewayPhase==1)return MaxHealth*(bCausewayPhaseComplete?.33f:.66f);
    if(CausewayPhase==2)return bCausewayPhaseComplete?1.f:MaxHealth*.33f;
    return bCausewayPhaseComplete?0.f:1.f;
}
FString ARogueEnemy::GetCausewayAttackName() const
{
    if(!IsCausewayKind(Kind)||bDead)return FString();
    if(CausewayConstructRole==1)return TEXT("BURIAL ANCHOR / Break it to release the chain");
    if(CausewayConstructRole==2)return TEXT("ECLIPSE CONDUCTOR / Break it to stop its crossing");
    if(GetCloseMeleeVisualPhase()>0)return TEXT("CLOSE STRIKE / Step outside its reach");
    if(CausewayRecoveryRemaining>0.f&&CausewayPattern>0)return TEXT("EXPOSED / Strike now");
    static const TCHAR* Names[]={TEXT("OATH THRUST / Step aside or flank the shield"),TEXT("GRAVE BOLT / Leave its lane or take cover"),
        TEXT("KERES DIVE / Leave the marked path"),TEXT("MOURNING BLAST / Leave the circle before it erupts"),TEXT("BURIAL CHAIN / Break the anchor or leave its reach"),
        TEXT("FUNERARY REAP / Circle behind the colossus"),TEXT("GORGON GAZE / Leave the cone or take cover"),TEXT("PHALANX ADVANCE / Leave its path"),
        TEXT("GRAVE CHORUS / Stop the one-time resurrection"),TEXT("EXECUTION / Dodge each committed swing"),TEXT("GATEBREAK / Flank its armor or strike during recovery"),
        TEXT("ECLIPSE CROSSING / Break a conductor or leave the crossing"),TEXT("BROKEN OATH / Flank the captain after its strike"),TEXT("FUNERAL PASSAGE / Leave the charge lane"),
        TEXT("ORACLE'S SENTENCE / Leave each captured warning"),TEXT("THREEFOLD MAW / Move through the gaps between cones")};
    if(Kind!=AeacusKind)return Names[Kind-OathboundHopliteKind];
    static const TCHAR* Boss[]={TEXT("JUDGEMENT LANES / Move between the lanes"),TEXT("WEIGHT OF SOULS / Leave the captured circles"),
        TEXT("GATE OF NIGHT / Cross inside the ring or retreat"),TEXT("THE ACCUSED / Break the finite host")};
    return Boss[FMath::Clamp(CausewayAttack,0,3)];
}
bool ARogueEnemy::CausewayContainsPoint(const FVector& Point) const
{
    for(const auto& F:CausewayFootprints)if(!F.bProjectile&&!F.bNonDamaging&&(!F.bRequiresConstruct||F.Construct.IsValid()&&!F.Construct->bDead&&!F.Construct->IsActorBeingDestroyed())&&RogueCausewayCombat::Contains(F,Point)&&
        ARogueHero::HasClearMeleePath(this,F.A,Point,3.f))return true;
    return false;
}

void ARogueEnemy::BeginCausewayWarning(bool Continue,int32 ForcedAttack)
{
    if(!Mode||!Mode->Hero||bDead||!IsCausewayKind(Kind))return;
    if(Kind==GraveCantorKind&&!Continue)
    {
        RogueCausewayCorpses::FReceipt Corpse;
        if(bCausewayResurrectionUsed||!RogueCausewayCorpses::ClaimNearest(Mode,GetActorLocation(),520.f,Corpse))
        {AttackCountdown=1.f;return;}
        bCausewayResurrectionUsed=true;CausewayResurrectionKind=Corpse.Kind;CausewayEnd=Corpse.Position;
    }
    if(!Continue)
    {
        if(Kind==AeacusKind&&bCausewayPhaseComplete&&CausewayPhase<3&&Health<=MaxHealth*(CausewayPhase==1?.66f:.33f)+.1f)
        {++CausewayPhase;bCausewayPhaseComplete=false;}
        CausewayStep=0;
        const int32 Patterns=Kind==AeacusKind?4:IsEliteKind(Kind)?2:1;
        CausewayAttack=ForcedAttack==INDEX_NONE?CausewayPattern%Patterns:FMath::Clamp(ForcedAttack,0,Patterns-1);
        CausewayStepCount=Kind==AeacusKind?CausewayPhase:Kind==ErinysExecutionerKind||Kind==OathbreakerCaptainKind&&CausewayAttack==0||Kind==FuneralCharioteerKind&&CausewayAttack==0?2:1;
    }
    const FVector ResurrectionPosition=CausewayEnd;
    for(auto& Construct:CausewayConstructs)if(Construct.IsValid())Construct->Destroy();CausewayConstructs.Reset();CausewayTetherAnchor.Reset();CausewayGazeExposure.Reset();
    CausewayFootprints.Reset();CausewayShots.Reset();CausewaySummonPoints.Reset();CausewayHitVictims.Reset();CausewayActiveRemaining=0.f;CausewayTetherVisualCountdown=0.f;
    CausewayOrigin=GetActorLocation();CausewayAim=(Mode->Hero->GetActorLocation()-CausewayOrigin).GetSafeNormal2D();
    if(CausewayAim.IsNearlyZero())CausewayAim=FVector::ForwardVector;
    EliteFacing=CausewayAim;CausewayEnd=CausewayOrigin;bCausewayCharge=false;CausewayActiveDuration=.25f;CausewaySlow=0.f;
    CausewayWindup=Kind==AeacusKind?1.15f:IsEliteKind(Kind)?1.05f:.85f;CausewayDamageScale=Kind==AeacusKind?1.1f:1.f;
    const FVector Side(-CausewayAim.Y,CausewayAim.X,0),Hero=Mode->Hero->GetActorLocation();
    const auto Circle=[&](FVector At,float Radius)
    {auto& F=CausewayFootprints.AddDefaulted_GetRef();F.A=At;F.Radius=Radius;};
    const auto Cone=[&](FVector At,FVector Aim,float Radius,float HalfAngle)
    {auto& F=CausewayFootprints.AddDefaulted_GetRef();F.Shape=ERogueCausewayShape::Cone;F.A=At;F.B=Aim;F.Radius=Radius;F.HalfAngle=HalfAngle;};
    const auto Ring=[&](FVector At,float Inner,float Outer)
    {auto& F=CausewayFootprints.AddDefaulted_GetRef();F.Shape=ERogueCausewayShape::Ring;F.A=At;F.InnerRadius=Inner;F.Radius=Outer;};
    const auto Lane=[&](FVector From,FVector To,float Width,bool Rounded=false)
    {auto& F=CausewayFootprints.AddDefaulted_GetRef();F.Shape=Rounded?ERogueCausewayShape::Capsule:ERogueCausewayShape::Lane;F.A=From;F.B=ClipDunesLane(From,To,3.f);F.Radius=Width;};
    const auto Charge=[&](float Length,float Width)
    {
        bCausewayCharge=true;CausewayActiveDuration=.65f;
        CausewayEnd=ClipDunesLane(CausewayOrigin,CausewayOrigin+CausewayAim*Length,CollisionRadius);
        Lane(CausewayOrigin,CausewayEnd,Width,true);
    };
    const auto Shot=[&](float Angle,float Bend)
    {
        auto& S=CausewayShots.AddDefaulted_GetRef();S.Aim=CausewayAim.RotateAngleAxis(Angle,FVector::UpVector);S.Bend=Bend;
        S.Origin=ClipDunesLane(CausewayOrigin,CausewayOrigin+S.Aim*(CollisionRadius+18.f),ARogueDunesBolt::Radius);FVector Before=S.Origin;
        for(int32 Segment=1;Segment<=ARogueDunesBolt::Segments;++Segment)
        {
            const FVector Wanted=ARogueDunesBolt::CurvePoint(S.Origin,S.Aim,Bend,ARogueDunesBolt::Duration*Segment/ARogueDunesBolt::Segments);
            const FVector End=ClipDunesLane(Before,Wanted,ARogueDunesBolt::Radius);
            if(!Before.Equals(End,.01f)){Lane(Before,End,ARogueDunesBolt::Radius+24.f,true);CausewayFootprints.Last().bProjectile=true;CausewayFootprints.Last().ProjectileGroup=CausewayShots.Num()-1;}
            if(!End.Equals(Wanted,1.f))break;Before=End;
        }
    };
    const auto CallAdds=[&](int32 Count)
    {
        for(int32 I=0;I<Count;++I)
        {
            const FVector At=ClipDunesLane(CausewayOrigin,CausewayOrigin+CausewayAim.RotateAngleAxis(-110.f+I*220.f/FMath::Max(1,Count-1),FVector::UpVector)*190.f,30.f);
            if(FVector::DistSquared2D(At,CausewayOrigin)<FMath::Square(90.f))continue;
            CausewaySummonPoints.Add(At);Circle(At,62.f);
        }
        Circle(ClipDunesLane(CausewayOrigin,Hero,3.f),80.f);CausewayWindup=1.25f;
    };
    switch(Kind)
    {
    case OathboundHopliteKind:Lane(CausewayOrigin,CausewayOrigin+CausewayAim*230.f,32.f);break;
    case SepulchralArbalistKind:Shot(0.f,0.f);CausewayWindup=1.f;break;
    case WingedKeresKind:Charge(380.f,CollisionRadius+20.f);CausewayWindup=.9f;break;
    case MourningIdolKind:
        Circle(CausewayOrigin,RogueCausewayCombat::IdolBlastRadius);
        CausewayWindup=RogueCausewayCombat::IdolWindup;CausewayActiveDuration=RogueCausewayCombat::IdolImpactDuration;
        CausewayDamageScale=RogueCausewayCombat::IdolDamageScale;break;
    case ChainBearerKind:
        if(auto* Anchor=SpawnCausewayConstruct(1,ClipDunesLane(CausewayOrigin,Hero+Side*150.f,22.f),4.4f))
        {CausewayTetherAnchor=Anchor;Circle(Anchor->GetActorLocation(),260.f);auto& F=CausewayFootprints.Last();F.bNonDamaging=true;F.bRequiresConstruct=true;F.Construct=Anchor;}
        CausewayWindup=1.1f;CausewayActiveDuration=3.f;break;
    case FuneraryColossusKind:Cone(CausewayOrigin,CausewayAim,275.f,100.f);CausewayWindup=1.1f;break;
    case GorgonSeerKind:Cone(CausewayOrigin,CausewayAim,480.f,27.f);CausewayWindup=1.1f;CausewayActiveDuration=2.1f;break;
    case PhalanxMarshalKind:Charge(430.f,CollisionRadius+20.f);Shot(-28.f,0.f);Shot(28.f,0.f);CausewayWindup=1.05f;break;
    case GraveCantorKind:CausewaySummonPoints.Add(ResurrectionPosition);Circle(ResurrectionPosition,70.f);CausewayFootprints.Last().bNonDamaging=true;CausewayWindup=1.25f;break;
    case ErinysExecutionerKind:Cone(CausewayOrigin,CausewayAim,CausewayStep?270.f:340.f,CausewayStep?90.f:30.f);CausewayWindup=CausewayStep?.85f:1.f;break;
    case GatebreakerTitanKind:
        for(int32 I=0;I<3;++I){const FVector At=CausewayOrigin+CausewayAim*(150.f+I*170.f);Lane(At-Side*180.f,At+Side*180.f,45.f);}
        CausewayWindup=1.2f;break;
    case EclipseHierophantKind:
        for(float Angle:{-45.f,45.f})
        {
            const FVector Ray=CausewayAim.RotateAngleAxis(Angle,FVector::UpVector);
            if(auto* Conductor=SpawnCausewayConstruct(2,ClipDunesLane(CausewayOrigin,Hero-Ray*230.f,22.f),2.1f))
            {Lane(Conductor->GetActorLocation(),Conductor->GetActorLocation()+Ray*460.f,30.f);auto& F=CausewayFootprints.Last();F.bRequiresConstruct=true;F.Construct=Conductor;}
        }
        CausewayWindup=1.15f;CausewayActiveDuration=.45f;break;
    case OathbreakerCaptainKind:
        if(CausewayAttack)Charge(560.f,CollisionRadius+24.f);
        else Cone(CausewayOrigin,CausewayAim,CausewayStep?320.f:260.f,CausewayStep?38.f:85.f);break;
    case FuneralCharioteerKind:
        if(!CausewayAttack)Charge(650.f,CollisionRadius+24.f);
        else for(float Angle:{-42.f,-14.f,14.f,42.f})Shot(Angle,Angle<0.f?65.f:-65.f);break;
    case GorgonOracleKind:
        if(!CausewayAttack){Cone(CausewayOrigin,CausewayAim,580.f,32.f);CausewayActiveDuration=2.1f;}
        else for(int32 I=0;I<3;++I)Circle(ClipDunesLane(CausewayOrigin,Hero+FVector(140,0,0).RotateAngleAxis(I*120.f,FVector::UpVector),3.f),78.f);break;
    case CerberanGatekeeperKind:
        if(!CausewayAttack)for(float Angle:{-75.f,0.f,75.f})Cone(CausewayOrigin,CausewayAim.RotateAngleAxis(Angle,FVector::UpVector),360.f,25.f);
        else {Ring(CausewayOrigin,140.f,350.f);Shot(-45.f,0.f);Shot(0.f,0.f);Shot(45.f,0.f);}break;
    case AeacusKind:
        if(CausewayAttack==0)
        {
            const int32 Count=CausewayPhase==3?4:3;
            for(int32 I=0;I<Count;++I){const FVector At=CausewayOrigin+Side*((I-(Count-1)*.5f)*180.f);Lane(At,At+CausewayAim*650.f,48.f);}
        }
        else if(CausewayAttack==1)
            for(int32 I=0;I<3;++I)Circle(ClipDunesLane(CausewayOrigin,Hero+FVector(145,0,0).RotateAngleAxis(I*120.f+CausewayStep*60.f,FVector::UpVector),3.f),82.f);
        else if(CausewayAttack==2)
        {Ring(CausewayOrigin,155.f+CausewayStep*35.f,315.f+CausewayStep*35.f);Shot(-40.f,70.f);Shot(40.f,-70.f);}
        else CallAdds(3);
        break;
    default:break;
    }
    TelegraphRemaining=CausewayWindup;TelegraphTarget=Hero;BeginWarningCast();
    const FLinearColor Color=Kind==MourningIdolKind?FLinearColor(.96f,.20f,.12f):
        Kind==ChainBearerKind?FLinearColor(.76f,.56f,.18f):FLinearColor(.83f,.29f,.22f);
    for(const auto& F:CausewayFootprints)
    {
        ARogueWarningSigil* Warning=nullptr;
        if(F.Shape==ERogueCausewayShape::Circle)Warning=ARogueWarningSigil::Spawn(GetWorld(),F.A,F.Radius,CausewayWindup,Color);
        else if(F.Shape==ERogueCausewayShape::Cone)Warning=ARogueWarningSigil::SpawnCone(GetWorld(),F.A,F.B,F.Radius,F.HalfAngle,CausewayWindup,Color);
        else if(F.Shape==ERogueCausewayShape::Ring)Warning=ARogueWarningSigil::SpawnRing(GetWorld(),F.A,F.InnerRadius,F.Radius,CausewayWindup,Color);
        else Warning=ARogueWarningSigil::SpawnLane(GetWorld(),F.A,F.B,F.Radius,CausewayWindup,Color,F.Shape==ERogueCausewayShape::Capsule);
        if(Warning)Warning->SetActivePresentation(Color,F.bNonDamaging?.09f:.16f,.86f,F.bNonDamaging?0.f:.3f);
        TrackWarning(Warning);
    }
    // One clean outer boundary per curved shot, without internal segment caps.
    for(int32 ShotIndex=0;ShotIndex<CausewayShots.Num();++ShotIndex)
    {
        TArray<TWeakObjectPtr<AActor>> Ribbon;
        for(int32 I=0;I<CausewayFootprints.Num()&&I<AttackWarnings.Num();++I)
            if(CausewayFootprints[I].ProjectileGroup==ShotIndex)Ribbon.Add(AttackWarnings[I]);
        ARogueWarningSigil::StyleDunesCast(Ribbon,ERogueDunesWarningStyle::Volley,Ribbon.Num());
    }
    Sprite->SetWorldFacing(CausewayAim);Sprite->PlayAnimation(ERogueAnimationState::Attack,true,CausewayWindup+.35f);
}

void ARogueEnemy::DamageCausewayVictims()
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending)return;
    const auto Hit=[&](AActor* Target)
    {
        if(!IsValid(Target)||CausewayHitVictims.Contains(Target)||!CausewayContainsPoint(Target->GetActorLocation()))return;
        CausewayHitVictims.Add(Target);const float Damage=ContactDamage*CausewayDamageScale;
        if(Target==Mode->Hero)
        {
            const float Before=Mode->Hero->Health;Mode->Hero->ReceiveDamage(Damage,DamageSource(TEXT("Pattern")));
            if(CausewaySlow>0.f&&Mode->Hero->Health<Before)Mode->Hero->ApplySlow(CausewaySlow,1.2f);
        }
        else if(auto* Ally=Cast<ARogueSummon>(Target))Ally->ReceiveDamage(Damage);
    };
    Hit(Mode->Hero);
    if(Mode->Summons)for(ARogueSummon* Ally:Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive())Hit(Ally);
}
void ARogueEnemy::SpawnCausewayAdds()
{
    if(!Mode||Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending)return;
    if(Kind==GraveCantorKind)
    {
        if(CausewaySummonCount>0||CausewayResurrectionKind==INDEX_NONE||CausewaySummonPoints.IsEmpty())return;
        // The receipt was spent at commitment. A blocked spawn or interrupted
        // cast cannot refund it, and the returned body can never yield rewards.
        if(auto* Returned=Mode->SpawnEnemy(CausewayResurrectionKind,&CausewaySummonPoints[0]))
        {
            Returned->bCausewayResurrected=Returned->bCausewaySummoned=true;Returned->Health=Returned->MaxHealth*.5f;
            Returned->AttackCountdown=1.25f;CausewayAdds.Add(Returned);++CausewaySummonCount;
        }
        return;
    }
    CausewayAdds.RemoveAll([](const TWeakObjectPtr<ARogueEnemy>& E){return !E.IsValid()||E->bDead||E->IsActorBeingDestroyed();});
    const int32 LivingLimit=Kind==AeacusKind?RogueCausewayCombat::MaximumLivingAdds:4;
    for(const FVector& At:CausewaySummonPoints)
    {
        if(CausewayAdds.Num()>=LivingLimit||CausewaySummonCount>=RogueCausewayCombat::MaximumSummonsPerCaster)break;
        if(auto* Add=Mode->SpawnEnemy(CausewaySummonCount%2?WingedKeresKind:OathboundHopliteKind,&At))
        {Add->bCausewaySummoned=true;Add->AttackCountdown=1.25f;CausewayAdds.Add(Add);++CausewaySummonCount;}
    }
}
void ARogueEnemy::ReleaseCausewayAttack()
{
    CausewayActiveRemaining=CausewayActiveDuration;
    // Projectile corridors disappear at release; released shots have their own
    // lifetime. Ground footprints remain only for their real active interval.
    for(int32 I=0;I<AttackWarnings.Num()&&I<CausewayFootprints.Num();++I)
        if(auto* W=Cast<ARogueWarningSigil>(AttackWarnings[I].Get()))
        {W->CompleteCast(!CausewayFootprints[I].bProjectile,bCausewayCharge?ERogueWarningActiveStyle::ChargeHead:ERogueWarningActiveStyle::Full);if(!CausewayFootprints[I].bProjectile&&!bCausewayCharge)W->ShowActiveImpact();}
    for(const auto& Shot:CausewayShots)ARogueDunesBolt::Spawn(this,Shot.Origin,Shot.Aim,Shot.Bend,ContactDamage,DamageSource(TEXT("Volley")));
    if(Kind==ChainBearerKind)TickCausewayTether(0.f);
    else if(!bCausewayCharge&&Kind!=GorgonSeerKind&&!(Kind==GorgonOracleKind&&CausewayAttack==0))DamageCausewayVictims();
    SpawnCausewayAdds();
}
void ARogueEnemy::FinishCausewayAttack()
{
    CausewayActiveRemaining=0.f;
    if(++CausewayStep<CausewayStepCount){BeginCausewayWarning(true);return;}
    for(auto& Warning:AttackWarnings)if(Warning.IsValid())Warning->Destroy();AttackWarnings.Reset();CausewayFootprints.Reset();CausewayShots.Reset();CausewaySummonPoints.Reset();
    for(auto& Construct:CausewayConstructs)if(Construct.IsValid())Construct->Destroy();CausewayConstructs.Reset();CausewayTetherAnchor.Reset();CausewayGazeExposure.Reset();
    ++CausewayPattern;if(Kind==AeacusKind)bCausewayPhaseComplete=true;
    const int32 Braziers=Kind==AeacusKind&&Mode&&Mode->Expedition?FMath::Clamp(Mode->Expedition->GetCausewayBrazierCount(),0,3):0;
    CausewayRecoveryRemaining=Kind==AeacusKind?2.1f+.3f*Braziers:IsEliteKind(Kind)?1.4f:Kind==GraveCantorKind?1.6f:Kind==MourningIdolKind?RogueCausewayCombat::IdolRecovery:.85f;
    AttackCountdown=CausewayRecoveryRemaining+(Kind==SepulchralArbalistKind||Kind==GraveCantorKind?1.7f:.75f);
}
void ARogueEnemy::CancelCausewayAttack()
{
    for(auto& Construct:CausewayConstructs)if(Construct.IsValid())Construct->Destroy();CausewayConstructs.Reset();CausewayTetherAnchor.Reset();CausewayGazeExposure.Reset();
    CausewayActiveRemaining=CausewayRecoveryRemaining=0.f;CausewayStep=0;CausewayStepCount=1;bCausewayCharge=false;
    CausewayFootprints.Reset();CausewayShots.Reset();CausewaySummonPoints.Reset();CausewayHitVictims.Reset();
    if(IsCausewayKind(Kind))for(auto& Warning:AttackWarnings)if(Warning.IsValid())Warning->Destroy();
    if(IsCausewayKind(Kind))AttackWarnings.Reset();
    // Caster removal clears its bounded reinforcements, never its released bolts.
    if(bDead||IsActorBeingDestroyed())
    {for(auto& Add:CausewayAdds)if(Add.IsValid())Add->Destroy();CausewayAdds.Reset();}
}
void ARogueEnemy::TickCausewayAttack(float Dt,const FVector& ToHero,FVector& MoveDirection)
{
    MoveDirection=FVector::ZeroVector;bCausewayMoving=false;
    PruneCausewayConstructWarnings();
    if(ShieldBreakStaggerRemaining>0.f)return;
    float Remaining=FMath::Max(0.f,Dt);
    while(Remaining>0.f&&(TelegraphRemaining>0.f||CausewayActiveRemaining>0.f))
    {
        if(TelegraphRemaining>0.f)
        {
            const float Step=FMath::Min(Remaining,TelegraphRemaining);TelegraphRemaining=FMath::Max(0.f,TelegraphRemaining-Step);Remaining-=Step;
            if(TelegraphRemaining<=0.f)ReleaseCausewayAttack();
        }
        else
        {
            const float Step=FMath::Min(Remaining,CausewayActiveRemaining);
            if(bCausewayCharge)
            {
                const FVector From=GetActorLocation();const float Progress=1.f-(CausewayActiveRemaining-Step)/CausewayActiveDuration;
                const FVector Wanted=FMath::Lerp(CausewayOrigin,CausewayEnd,Progress),To=ClipDunesLane(From,Wanted,CollisionRadius);
                SetActorLocation(To);bCausewayMoving=!From.Equals(To,.1f);
                auto Full=CausewayFootprints;CausewayFootprints.Reset();FRogueCausewayFootprint Head;
                Head.Shape=ERogueCausewayShape::Capsule;Head.A=From;Head.B=To;Head.Radius=Full[0].Radius;CausewayFootprints.Add(Head);
                DamageCausewayVictims();CausewayFootprints=MoveTemp(Full);
                for(auto& W:AttackWarnings)if(auto* Sigil=Cast<ARogueWarningSigil>(W.Get()))Sigil->ShowActiveImpact();
                if(!To.Equals(Wanted,1.f))CausewayActiveRemaining=Step;
            }
            else if(Kind==GorgonSeerKind||Kind==GorgonOracleKind&&CausewayAttack==0)TickCausewayGaze(Step);
            else if(Kind==ChainBearerKind)TickCausewayTether(Step);
            // The priest's blast lands once at release. Its brief impact pose
            // is visual recovery, not a lingering field that catches arrivals.
            else if(Kind!=MourningIdolKind)DamageCausewayVictims();
            CausewayActiveRemaining=FMath::Max(0.f,CausewayActiveRemaining-Step);Remaining-=Step;
            if(CausewayActiveRemaining<=0.f)FinishCausewayAttack();
        }
        if(bDead||IsActorBeingDestroyed()||Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending)return;
    }
    if(CausewayRecoveryRemaining>0.f){CausewayRecoveryRemaining=FMath::Max(0.f,CausewayRecoveryRemaining-Remaining);return;}
    if(HasCommittedAttack())return;
    const bool Ranged=Kind==SepulchralArbalistKind||Kind==GorgonSeerKind||Kind==GraveCantorKind||Kind==EclipseHierophantKind||Kind==GorgonOracleKind;
    const float Range=Kind==AeacusKind?850.f:Kind==MourningIdolKind?RogueCausewayCombat::IdolCommitRange:Ranged?650.f:IsEliteKind(Kind)||Kind>=ErinysExecutionerKind?560.f:Kind==WingedKeresKind||Kind==PhalanxMarshalKind?430.f:320.f;
    if(AttackCountdown<=0.f&&ToHero.SizeSquared2D()<=FMath::Square(Range)&&Mode->Hero->IsPointInCombatView(GetActorLocation(),25.f)&&
        Mode->TryBeginEnemyAttack(this,Kind==AeacusKind?5.5f:IsEliteKind(Kind)?3.f:1.2f,Kind==AeacusKind||IsEliteKind(Kind)))
    {BeginCausewayWarning();return;}
    // The procession follows its permanent run-clock slot in the formation
    // pass below, while retaining this independent contact/ability channel.
    if(IsFuneralProcessionMember())return;
    FVector Desired=IsFlyingKind(Kind)?ToHero:ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Mode->Hero->GetActorLocation(),CollisionRadius,this)-GetActorLocation();
    Desired=Desired.GetSafeNormal2D();
    if(Ranged&&ToHero.SizeSquared2D()<FMath::Square(280.f))Desired=-Desired;
    else if(Ranged&&ToHero.SizeSquared2D()<FMath::Square(440.f))Desired=FVector(-Desired.Y,Desired.X,0)*.4f;
    else if(Kind==AeacusKind&&ToHero.SizeSquared2D()<FMath::Square(380.f))Desired=FVector::ZeroVector;
    if(!Desired.IsNearlyZero())
    {
        Desired=(Desired+Mode->GetEnemySeparation(this,GetActorLocation())*.8f).GetClampedToMaxSize(1.f);
        const FVector Before=GetActorLocation();SetActorLocation(ResolveEnemyMovement(Before,Before+Desired*MoveSpeed*(1.f-GetMovementSlow())*FMath::Min(.1f,Remaining)));
        bCausewayMoving=FVector::DistSquared2D(Before,GetActorLocation())>.01f;Sprite->SetWorldFacing(Desired);EliteFacing=Desired;
    }
}

int32 ARogueEnemy::GetCausewayVisualPose() const
{
    if(IsCausewayConstruct())return 0;
    if(!IsCausewayKind(Kind))return 0;
    const bool Boss=Kind==AeacusKind;
    if(bDead)return (Boss?22:14)+(CausewayDeathAge>=.3f?1:0);
    if(GetCloseMeleeVisualPhase()>0)return GetCloseMeleeVisualPhase()==2?6:8;
    const int32 Base=Boss?4+CausewayAttack*4:CausewayAttack?10:4;
    if(TelegraphRemaining>0.f)return Base+(TelegraphRemaining<=CausewayWindup*.5f?1:0);
    if(CausewayActiveRemaining>0.f)return Base+2+(Boss&&CausewayActiveRemaining<CausewayActiveDuration*.5f?1:0);
    if(CausewayRecoveryRemaining>0.f&&CausewayPattern>0)return Boss?20+FMath::FloorToInt(CausewayVisualAge*3.f)%2:CausewayAttack?13:8+FMath::FloorToInt(CausewayVisualAge*3.f)%2;
    return (bCausewayMoving?2:0)+FMath::FloorToInt(CausewayVisualAge*(bCausewayMoving?6.f:2.f))%2;
}
void ARogueEnemy::UpdateCausewayArt(float Dt)
{
    if(!IsCausewayKind(Kind)||!bCausewayHasArt||!CausewayArt)return;
    if(IsCausewayConstruct()&&bDead){CausewayArt->SetVisibility(false);return;}
    if(!Mode||Mode->Phase==ERoguePhase::Playing||bDead&&(Mode->Phase==ERoguePhase::Defeat||Mode->Phase==ERoguePhase::Victory))
    {CausewayVisualAge+=FMath::Max(0.f,Dt);if(bDead)CausewayDeathAge+=FMath::Max(0.f,Dt);}
    const int32 Pose=GetCausewayVisualPose();
    const float Sign=Sprite->GetRelativeScale3D().X<0.f?-1.f:1.f;
    RogueCausewayArt::Pose(CausewayArt,GetCausewayArtName(),Pose,Sign);LastCausewayPose=Pose;
    CausewayArt->SetTint(Sprite->SpriteTint*RogueCausewayArt::BodyExposure(GetCausewayArtName()));CausewayArt->SetTranslucentSortPriority(0);
    const FVector Foot=GetActorLocation()+FVector(0,0,2);const auto* Settings=GetDefault<URendererSettings>();
    const FVector Sort=Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis?Settings->TranslucentSortAxis:RogueWorldProjection::Forward();
    CausewayArt->SetTranslucencySortDistanceOffset(FVector::DotProduct(Foot-CausewayArt->Bounds.Origin,Sort));
    CausewayArt->SetVisibility(true);Sprite->SetVisibility(false);
}

#if WITH_DEV_AUTOMATION_TESTS
bool ARogueEnemy::DebugBeginCausewayAttack(int32 Attack,int32 Phase)
{
    if(!Mode||Mode->Phase!=ERoguePhase::Playing||bDead||!IsCausewayKind(Kind))return false;
    CancelSpecialAttack();if(Phase>0){CausewayPhase=FMath::Clamp(Phase,1,3);bCausewayPhaseComplete=false;}
    BeginCausewayWarning(false,Attack);UpdateCausewayArt(0.f);return TelegraphRemaining>0.f;
}
#endif
