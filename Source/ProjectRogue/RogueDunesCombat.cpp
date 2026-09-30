#include "RogueEnemy.h"
#include "RogueDunesBolt.h"
#include "RogueDunesArt.h"
#include "RogueDunesAnimation.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueArena.h"
#include "RogueSpriteComponent.h"
#include "RogueArtSpriteComponent.h"
#include "RogueWarningSigil.h"
#include "RogueSummon.h"
#include "RogueSummonDirector.h"
#include "RogueWorldProjection.h"
#include "RogueAudio.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Engine/RendererSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
const FLinearColor DunesWarning(.95f,.40f,.10f);
constexpr float TalosStompRadius=125.f, TalosBeamWidth=35.f;
}

bool ARogueEnemy::ConfigureDunesLateVariant(ERogueDunesLateVariant Variant)
{
    // Configure once at spawn. Reinitialization restores the base archetype;
    // repeated calls cannot stack durability or alter an in-flight warning.
    if(bDead||IsActorBeingDestroyed()||HasCommittedAttack()||DunesLateVariant!=ERogueDunesLateVariant::None)return false;
    const bool Vanguard=Variant==ERogueDunesLateVariant::ArmoredVanguard&&Kind==DuneHopliteKind;
    const bool Veteran=Variant==ERogueDunesLateVariant::VeteranSpellcaster&&Kind==EmberLamiaKind;
    if(!Vanguard&&!Veteran)return false;
    DunesLateVariant=Variant;
    const float HealthScale=Vanguard?2.f:1.8f;
    MaxHealth*=HealthScale;Health*=HealthScale;ContactDamage*=Vanguard?1.12f:1.10f;
    InitializeDunes();
    return true;
}

float ARogueEnemy::GetDunesVolleyBend(int32 Shot) const
{
    if(Kind==SpearCommanderKind)return 0.f;
    const bool Veteran=DunesLateVariant==ERogueDunesLateVariant::VeteranSpellcaster;
    const int32 Pattern=Veteran?DunesPattern:DunesStep;
    return (Shot%2?1.f:-1.f)*(Pattern%2?-1.f:1.f)*(Veteran?55.f:85.f);
}

float ARogueEnemy::GetDunesVolleyAngle(int32 Shot,int32 Count) const
{
    if(DunesLateVariant==ERogueDunesLateVariant::VeteranSpellcaster)
        return (Shot-(Count-1)*.5f)*22.f+(DunesPattern%2?11.f:-11.f);
    return (Shot-(Count-1)*.5f)*19.f+(DunesStep%2?9.5f:0.f);
}

void ARogueEnemy::InitializeDunes()
{
    CancelDunesAttack();DunesPhase=1;DunesPattern=0;DunesVisualAge=DunesDeathAge=0.f;bDunesPhasePatternComplete=false;
    DunesOrigin=DunesEnd=DunesPreviousVisualLocation=GetActorLocation();bDunesHasArt=false;
    const bool ContactSheet=Kind==2||Kind==7||Kind==11;
    if(!IsDunesKind(Kind)&&!ContactSheet&&!(Kind==ShieldSkeletonKind&&Mode&&Mode->IsAshenDunes()))
    {if(DunesArt)DunesArt->SetVisibility(false);return;}
    if(!DunesArt){DunesArt=NewObject<URogueArtSpriteComponent>(this);DunesArt->SetupAttachment(RootComponent);DunesArt->RegisterComponent();}
    static const TCHAR* Names[]={TEXT("DuneHoplite"),TEXT("SandScorpion"),TEXT("EmberLamia"),TEXT("BronzeSentinel"),TEXT("SandboundShade"),
        TEXT("SpearCommander"),TEXT("ScorpionKing"),TEXT("OracleLamia"),TEXT("BronzeGuardian"),TEXT("Talos")};
    DunesArtName=ContactSheet?FName(Kind==2?TEXT("SpiritMelee"):Kind==7?TEXT("ArcherMelee"):TEXT("OracleMelee")):
        FName(Names[Kind==ShieldSkeletonKind?0:Kind-DuneHopliteKind]);
    if(DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard)DunesArtName=TEXT("SpearCommander");
    else if(DunesLateVariant==ERogueDunesLateVariant::VeteranSpellcaster)DunesArtName=TEXT("OracleLamia");
    LastDunesArtPose=INDEX_NONE;
    const float Height=Sprite->GetSpriteHeight();
    const auto LegacySize=ContactSheet?FVector2D(Sprite->GetSpriteWidth(),Height):
        RogueDunesArt::Configure(DunesArt,DunesArtName,Height,Height);
    DunesArtSize=RogueDunesAnimation::Configure(DunesArt,DunesArtName,LegacySize);
    if(DunesLateVariant!=ERogueDunesLateVariant::None)
        if(auto* Material=Cast<UMaterialInstanceDynamic>(DunesArt->GetMaterial(0)))
        {
            // Reused champion drawings retain ordinary size and sampling.
            const float Aspect=DunesArtSize.X/FMath::Max(1.f,DunesArtSize.Y);
            Material->SetScalarParameterValue(TEXT("GridX"),FMath::RoundToFloat(48.f*FMath::Min(1.f,Aspect)));
            Material->SetScalarParameterValue(TEXT("GridY"),FMath::RoundToFloat(48.f/FMath::Max(1.f,Aspect)));
        }
    bDunesHasArt=!DunesArtSize.IsNearlyZero();
    if(!bDunesHasArt)UE_LOG(LogTemp,Error,TEXT("Required authored animation sheet is missing: %s"),*DunesArtName.ToString());
    DunesArt->SetVisibility(bDunesHasArt&&!ContactSheet);Sprite->SetVisibility(!bDunesHasArt||ContactSheet);
    if(Kind==TalosKind||Kind==ScorpionMinibossKind)DunesRecoveryRemaining=AttackCountdown=2.5f;
    UpdateDunesArt(0.f);
}

int32 ARogueEnemy::GetDunesVisualPose() const
{
    const bool ContactSheet=Kind==2||Kind==7||Kind==11;
    const int32 Melee=GetCloseMeleeVisualPhase();
    if(ContactSheet)return Melee==1?(GetCloseMeleeProgress()<.5f?0:1):Melee==2?2:3;
    if(!IsDunesKind(Kind)&&Kind!=ShieldSkeletonKind)return 0;
    const bool Boss=Kind==TalosKind;
    if(bDead)return (Boss?22:14)+(DunesDeathAge>=.3f?1:0);
    if(Melee>0)
    {
        const bool SecondaryMelee=Kind==SandScorpionKind||Kind==EmberLamiaKind||Kind==SandboundShadeKind||
            Kind==SpearCommanderKind||Kind==ScorpionMinibossKind||Kind==BronzeGuardianKind||DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard;
        const int32 MeleeBase=SecondaryMelee?10:4;
        if(Melee==1)return MeleeBase+(GetCloseMeleeProgress()<.5f?0:1);
        if(Melee==2)return MeleeBase+2;
        return Boss?7:SecondaryMelee?13:8+(GetCloseMeleeProgress()>=.5f?1:0);
    }
    const int32 VisibleStep=DunesRecoveryRemaining>0.f?FMath::Max(0,DunesStep-1):DunesStep;
    const bool Secondary=(DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard||Kind==SpearCommanderKind||Kind==ScorpionMinibossKind||Kind==BronzeGuardianKind)?DunesAttack==1:
        (Kind==EmberLamiaKind||Kind==EliteLamiaKind)&&(VisibleStep%2==1);
    const int32 Base=Boss?4+FMath::Clamp(DunesAttack,0,3)*4:Secondary?10:4;
    if(TelegraphRemaining>0.f)
        return Base+(TelegraphRemaining<=DunesWindup*.5f?1:0);
    if(DunesActiveRemaining>0.f)
        return Base+2+((Boss||!Secondary)&&DunesActiveRemaining<=(bDunesCharge?.6f:.32f)*.5f?1:0);
    if(DunesRecoveryRemaining>0.f&&DunesPattern>0)
    {
        if(Boss)return 20+(FMath::FloorToInt(DunesVisualAge*3.f)%2);
        if(Secondary)return 13;
        const float Duration=Kind==ScorpionMinibossKind?1.65f:IsEliteKind(Kind)?1.35f:.65f;
        return DunesRecoveryRemaining>Duration*.5f?8:9;
    }
    if(ShieldBreakStaggerRemaining>0.f)return 13;
    const int32 Locomotion=FMath::FloorToInt(DunesVisualAge*(bDunesMoving?6.f:2.f))%2;
    // The Guardian's other raised-hammer pose reads as attack anticipation.
    if(Kind==BronzeGuardianKind&&bDunesMoving)return Locomotion?3:0;
    return (bDunesMoving?2:0)+Locomotion;
}

float ARogueEnemy::GetDunesStandingWidth() const
{
    if(const auto* Sheet=RogueDunesAnimation::Sheet(DunesArtName))
    {
        const auto& Frame=Sheet->Frames[0];
        return DunesArtSize.X*(Frame.MaxX-Frame.MinX)/Frame.W;
    }
    return DunesArtSize.X;
}

FString ARogueEnemy::GetDunesAttackName() const
{
    if(!IsDunesKind(Kind)||bDead)return FString();
    if(GetCloseMeleeVisualPhase()>0)return TEXT("CLOSE STRIKE / Step outside its reach");
    if(DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard)return TEXT("VANGUARD LUNGE / Leave its path");
    if(DunesLateVariant==ERogueDunesLateVariant::VeteranSpellcaster)return TEXT("VETERAN VOLLEY / Move between the bolts");
    if(IsDunesCoreExposed())return TEXT("OVERHEATED CORE / Strike now");
    if(Kind==TalosKind)
    {
        static const TCHAR* Names[]={TEXT("MARCHING RUIN / Leave the marked ground"),TEXT("SOLAR LANCE / Step aside or use pillar cover"),
            TEXT("FALLING COLONNADE / Leave the marked lanes"),TEXT("FURNACE RINGS / Follow the openings")};
        return Names[FMath::Clamp(DunesAttack,0,3)];
    }
    if(DunesRecoveryRemaining>0.f)return TEXT("EXPOSED / Strike now");
    if(Kind==SpearCommanderKind)return DunesAttack==0?TEXT("SUNSPEAR VOLLEY / Move between the lanes"):TEXT("COMMANDER'S THRUST / Flank the shield");
    if(Kind==ScorpionMinibossKind)return DunesAttack==0?TEXT("BURIED FURY / Leave the marked ground"):TEXT("TAIL REAP / Circle behind the scorpion");
    if(Kind==EliteLamiaKind)return TEXT("EMBER WEAVE / Move between the curved volleys");
    if(Kind==BronzeGuardianKind)return DunesAttack==0?TEXT("BRONZE CHARGE / Leave its path"):TEXT("AFTERSHOCK / Follow the openings");
    return FString();
}

float ARogueEnemy::GetDunesPhaseDamageFloor() const
{
    if(Kind!=TalosKind)return 0.f;
    if(DunesPhase==1)return MaxHealth*(bDunesPhasePatternComplete?.33f:.66f);
    if(DunesPhase==2)return bDunesPhasePatternComplete?1.f:MaxHealth*.33f;
    return bDunesPhasePatternComplete?0.f:1.f;
}

FVector ARogueEnemy::ClipDunesLane(FVector Start,FVector End,float Radius) const
{
    const float Distance=FVector::Dist2D(Start,End);const int32 Steps=FMath::Max(1,FMath::CeilToInt(Distance/16.f));
    FVector Last=Start;
    for(int32 Index=1;Index<=Steps;++Index)
    {
        const FVector Candidate=FMath::Lerp(Start,End,float(Index)/Steps);
        if(!ARogueHero::HasClearMeleePath(this,Last,Candidate,Radius))break;
        Last=Candidate;
    }
    return Last;
}

bool ARogueEnemy::DunesContainsPoint(const FVector& Point) const
{
    for(const auto& F:DunesFootprints)
    {
        if(F.Shape==0&&FVector::DistSquared2D(Point,F.A)<=FMath::Square(F.Radius))return true;
        if(F.Shape==2&&PointInCone(F.A,F.B,Point,F.Radius,F.HalfAngle)&&ARogueHero::HasClearMeleePath(this,F.A,Point,3.f))return true;
        if(F.Shape==3)
        {
            const FVector Closest=FMath::ClosestPointOnSegment(Point,F.A,F.B);
            if(FVector::DistSquared2D(Point,Closest)<=FMath::Square(F.Radius))return true;
        }
        if(F.Shape==1)
        {
            const FVector Aim=(F.B-F.A).GetSafeNormal2D(),Offset=Point-F.A;const float Along=FVector::DotProduct(Offset,Aim);
            if(Along>=0.f&&Along<=FVector::Dist2D(F.A,F.B)&&FMath::Abs(Offset.X*Aim.Y-Offset.Y*Aim.X)<=F.Radius)return true;
        }
    }
    return false;
}

void ARogueEnemy::BeginDunesWarning(bool bContinue)
{
    if(!Mode||!Mode->Hero)return;
    DunesFootprints.Reset();DunesShotDirections.Reset();DunesHitVictims.Reset();DunesActiveRemaining=0.f;
    if(!bContinue)
    {
        DunesStep=0;DunesStepCount=1;
        DunesOrigin=GetActorLocation();
        DunesAim=(Mode->Hero->GetActorLocation()-DunesOrigin).GetSafeNormal2D();if(DunesAim.IsNearlyZero())DunesAim=FVector::ForwardVector;
        if(Kind==TalosKind)
        {
            if(DunesPhase<3&&bDunesPhasePatternComplete&&Health<=MaxHealth*(DunesPhase==1?.66f:.33f))
            {++DunesPhase;bDunesPhasePatternComplete=false;DunesPattern=0;}
            static const int32 Phase1[]={0,1,0,1},Phase2[]={2,0,1,2},Phase3[]={3,2,0,1};
            DunesAttack=(DunesPhase==1?Phase1:DunesPhase==2?Phase2:Phase3)[DunesPattern%4];
            DunesStepCount=DunesAttack==0?DunesPhase+1:DunesAttack==1?3:DunesAttack==3?3:1;
        }
        else if(Kind==SpearCommanderKind||Kind==ScorpionMinibossKind||Kind==BronzeGuardianKind)DunesAttack=DunesPattern%2;
        else DunesAttack=0;
        if(DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard)DunesAttack=1;
        if(Kind==EliteLamiaKind)DunesStepCount=3;
    }
    // Every repeat gets its own full warning. Long/stuttering frames never
    // consume the next warning or retarget an already captured footprint.
    DunesWindup=Kind==TalosKind?1.2f:Kind==ScorpionMinibossKind?1.2f:IsEliteKind(Kind)?1.05f:.85f;
    if(DunesLateVariant==ERogueDunesLateVariant::VeteranSpellcaster)DunesWindup=1.f;
    TelegraphRemaining=DunesWindup;BeginWarningCast();
    bDunesCharge=false;bDunesProjectileCast=false;EliteFacing=DunesAim;
    const auto Circle=[&](FVector Center,float Radius){FDunesFootprint F;F.A=Center;F.Radius=Radius;DunesFootprints.Add(F);AddWarning(Center,Radius,TelegraphRemaining,DunesWarning);};
    TArray<int32> VolleySegments;
    const auto Lane=[&](FVector A,FVector B,float Width,bool bClip=true,bool bRounded=false)
    {
        if(bClip)B=ClipDunesLane(A,B,Width);
        if(!bRounded&&FVector::DistSquared2D(A,B)<FMath::Square(3.f))return;
        FDunesFootprint F;F.Shape=bRounded?3:1;F.A=A;F.B=B;F.Radius=Width;DunesFootprints.Add(F);
        AddLaneWarning(A,B,Width,TelegraphRemaining,DunesWarning,bRounded);
    };
    const auto Cone=[&](float Range,float HalfAngle)
    {FDunesFootprint F;F.Shape=2;F.A=GetActorLocation();F.B=DunesAim;F.Radius=Range;F.HalfAngle=HalfAngle;DunesFootprints.Add(F);AddConeWarning(F.A,F.B,Range,HalfAngle,TelegraphRemaining,DunesWarning);};
    const auto GappedRing=[&](float Radius)
    {
        // Two broad opposed openings remain fixed for the whole sequence.
        // Both visible warnings and hit tests are these same short arc chords.
        for(int32 Segment=0;Segment<16;++Segment)
        {
            const float Angle=(Segment+.5f)*22.5f;
            if(FMath::Abs(FMath::FindDeltaAngleDegrees(Angle,0.f))<34.f||FMath::Abs(FMath::FindDeltaAngleDegrees(Angle,180.f))<34.f)continue;
            const FVector A=DunesOrigin+DunesAim.RotateAngleAxis(Segment*22.5f,FVector::UpVector)*Radius;
            const FVector B=DunesOrigin+DunesAim.RotateAngleAxis((Segment+1)*22.5f,FVector::UpVector)*Radius;
            Lane(A,B,23.f,false);
        }
    };
    if(Kind==TalosKind)
    {
        if(DunesAttack==0)
        {
            TelegraphTarget=Mode->Hero->GetActorLocation();Circle(TelegraphTarget,TalosStompRadius);
            // Final phase adds a delayed second location, never an unannounced hit.
            if(DunesPhase>=3)Circle(TelegraphTarget+DunesAim.RotateAngleAxis(90,FVector::UpVector)*260.f,90.f);
        }
        else if(DunesAttack==1)
        {
            const FVector Aim=DunesAim.RotateAngleAxis(-24.f+DunesStep*24.f,FVector::UpVector);
            Lane(DunesOrigin+Aim*(CollisionRadius+12.f),DunesOrigin+Aim*950.f,TalosBeamWidth);
        }
        else if(DunesAttack==2)
        {
            const FVector Side(-DunesAim.Y,DunesAim.X,0);
            TelegraphTarget=Mode->Hero->GetActorLocation();
            for(int32 I=-1;I<=1;++I)
            {
                const FVector Center=TelegraphTarget+Side*(I*210.f);
                Lane(Center-DunesAim*340.f,Center+DunesAim*340.f,42.f);
            }
        }
        else GappedRing(210.f+DunesStep*140.f);
    }
    else if(Kind==EmberLamiaKind||Kind==EliteLamiaKind||Kind==SpearCommanderKind&&DunesAttack==0)
    {
        bDunesProjectileCast=true;
        const int32 Count=(Kind==EliteLamiaKind||DunesLateVariant==ERogueDunesLateVariant::VeteranSpellcaster?5:3)+FMath::Clamp(Mode->RunDifficulty.ExtraProjectiles,0,3);
        for(int32 I=0;I<Count;++I)
        {
            const FVector Aim=DunesAim.RotateAngleAxis(GetDunesVolleyAngle(I,Count),FVector::UpVector);
            DunesShotDirections.Add(Aim);
            const float Bend=GetDunesVolleyBend(I);
            const FVector Start=GetActorLocation()+Aim*(CollisionRadius+18.f);
            const int32 First=DunesFootprints.Num();
            for(int32 P=0;P<ARogueDunesBolt::Segments;++P)
            {
                const FVector A=ARogueDunesBolt::CurvePoint(Start,Aim,Bend,P*ARogueDunesBolt::Duration/ARogueDunesBolt::Segments);
                const FVector B=ARogueDunesBolt::CurvePoint(Start,Aim,Bend,(P+1)*ARogueDunesBolt::Duration/ARogueDunesBolt::Segments);
                const bool Blocked=!ARogueHero::HasClearMeleePath(this,A,B,ARogueDunesBolt::Radius);
                FVector End=B;
                if(Blocked)
                {
                    // Preview clips against the same terrain query as the bolt.
                    // Refine only the visual endpoint; projectile physics is unchanged.
                    float Low=0.f,High=1.f;
                    for(int32 J=0;J<12;++J)
                    {
                        const float Mid=(Low+High)*.5f;
                        if(ARogueHero::HasClearMeleePath(this,A,FMath::Lerp(A,B,Mid),ARogueDunesBolt::Radius))Low=Mid;else High=Mid;
                    }
                    End=FMath::Lerp(A,B,Low);
                }
                Lane(A,End,ARogueDunesBolt::Radius+24.f,false,true);
                if(Blocked)break;
            }
            VolleySegments.Add(DunesFootprints.Num()-First);
        }
    }
    else if(Kind==SandScorpionKind||Kind==ScorpionMinibossKind&&DunesAttack==0)
    {
        const FVector Target=Mode->Hero->GetActorLocation();
        DunesEnd=ClipDunesLane(GetActorLocation(),Target,CollisionRadius);
        TelegraphTarget=DunesEnd;Circle(DunesEnd,Kind==SandScorpionKind?85.f:135.f);
    }
    else if(DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard||Kind==SandboundShadeKind||Kind==BronzeGuardianKind&&DunesAttack==0)
    {
        bDunesCharge=true;DunesOrigin=GetActorLocation();
        const float Reach=DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard?240.f:Kind==SandboundShadeKind?300.f:480.f;
        DunesEnd=ClipDunesLane(DunesOrigin,DunesOrigin+DunesAim*Reach,CollisionRadius);
        Lane(DunesOrigin-DunesAim*CollisionRadius,DunesEnd+DunesAim*CollisionRadius,CollisionRadius+18.f,false);
    }
    else if(Kind==BronzeGuardianKind)GappedRing(310.f);
    else Cone(Kind==DuneHopliteKind?195.f:Kind==SpearCommanderKind?280.f:Kind==ScorpionMinibossKind?310.f:255.f,
        Kind==DuneHopliteKind||Kind==SpearCommanderKind?18.f:Kind==ScorpionMinibossKind?100.f:62.f);
    if(AttackWarnings.Num()!=DunesFootprints.Num()||DunesFootprints.IsEmpty())
    {CancelSpecialAttack();AttackCountdown=.6f;return;} // Never deliver a partially warned attack under saturation.
    ERogueDunesWarningStyle WarningStyle=ERogueDunesWarningStyle::Sweep;
    if(Kind==TalosKind)
    {
        static const ERogueDunesWarningStyle Styles[]={ERogueDunesWarningStyle::Stomp,ERogueDunesWarningStyle::Beam,ERogueDunesWarningStyle::Columns,ERogueDunesWarningStyle::Rings};
        WarningStyle=Styles[FMath::Clamp(DunesAttack,0,3)];
    }
    else if(bDunesProjectileCast)WarningStyle=ERogueDunesWarningStyle::Volley;
    else if(bDunesCharge)WarningStyle=ERogueDunesWarningStyle::Charge;
    else if(Kind==SandScorpionKind||Kind==ScorpionMinibossKind&&DunesAttack==0)WarningStyle=ERogueDunesWarningStyle::Burrow;
    else if(Kind==BronzeGuardianKind)WarningStyle=ERogueDunesWarningStyle::Rings;
    else if(Kind==DuneHopliteKind||Kind==SpearCommanderKind)WarningStyle=ERogueDunesWarningStyle::Thrust;
    if(bDunesProjectileCast)
    {
        int32 First=0;
        for(int32 Count:VolleySegments)
        {
            TArray<TWeakObjectPtr<AActor>> Ribbon;
            for(int32 I=0;I<Count;++I)Ribbon.Add(AttackWarnings[First++]);
            ARogueWarningSigil::StyleDunesCast(Ribbon,WarningStyle,Count);
        }
    }
    else ARogueWarningSigil::StyleDunesCast(AttackWarnings,WarningStyle);
    if(Kind==TalosKind&&DunesAttack==2)
    {
        for(URogueArtSpriteComponent* Column:DunesColumns)if(IsValid(Column))Column->DestroyComponent();
        DunesColumns.Reset();DunesColumnSizes.Reset();DunesColumnLanes.Reset();DunesColumnSpans.Reset();
        for(int32 LaneIndex=0;LaneIndex<DunesFootprints.Num();++LaneIndex)
        {
            const auto& Footprint=DunesFootprints[LaneIndex];
            const float Length=FVector::Dist2D(Footprint.A,Footprint.B);
            const auto* Definition=RogueDunesArt::Definition(TEXT("DuneColumn"));
            const float Aspect=float(Definition->W)/Definition->H;
            const int32 Pieces=FMath::Max(1,FMath::CeilToInt(Length*Aspect/(2.f*Footprint.Radius)));
            const auto Region=RogueDunesArt::Region(TEXT("DuneColumn"));
            for(int32 Piece=0;Piece<Pieces;++Piece)
            {
                auto* Column=NewObject<URogueArtSpriteComponent>(this);Column->SetupAttachment(RootComponent);Column->RegisterComponent();
                const FVector2D Dimensions=RogueDunesArt::Configure(Column,TEXT("DuneColumn"),2.f*Footprint.Radius,Length/Pieces);
                DunesColumnSizes.Add(Dimensions);DunesColumnLanes.Add(LaneIndex);
                DunesColumnSpans.Add(FVector2D(float(Piece)/Pieces,float(Piece+1)/Pieces));
                const FVector Foot=FMath::Lerp(Footprint.A,Footprint.B,(Piece+1.f-Region.Anchor.Y)/Pieces);
                Column->SetWorldLocation(Foot+URogueArtSpriteComponent::AnchorOffset(Dimensions.X,Dimensions.Y,Region.Anchor)+RogueWorldProjection::GroundClearanceOffset(Dimensions.Y,Region.Anchor));
                DunesColumns.Add(Column);
            }
        }
    }
    Sprite->SetWorldFacing(DunesAim);
    Sprite->PlayAnimation(ERogueAnimationState::Attack,true,DunesWindup+.35f);
}

void ARogueEnemy::DamageDunesVictims()
{
    if(!Mode||Mode->Phase!=ERoguePhase::Playing||Mode->bVictoryPending)return;
    const auto Hit=[&](AActor* Victim)
    {
        if(!IsValid(Victim)||DunesHitVictims.Contains(Victim)||!DunesContainsPoint(Victim->GetActorLocation()))return;
        // Telegraphs encode center-point hit geometry; no hidden radius expansion.
        if(bDunesCharge&&!ARogueHero::HasClearMeleePath(this,GetActorLocation(),Victim->GetActorLocation(),3.f))return;
        DunesHitVictims.Add(Victim);
        const float Amount=ContactDamage*(Kind==TalosKind?1.2f:IsEliteKind(Kind)?1.15f:1.f);
        if(Victim==Mode->Hero)Mode->Hero->ReceiveDamage(Amount,DamageSource(Kind==TalosKind?(DunesAttack==0?TEXT("MarchingRuin"):DunesAttack==1?TEXT("SolarLance"):DunesAttack==2?TEXT("FallingColonnade"):TEXT("FurnaceRings")):TEXT("Pattern")));
        else if(auto* Ally=Cast<ARogueSummon>(Victim))Ally->ReceiveDamage(Amount);
    };
    Hit(Mode->Hero);
    if(Mode->Summons)for(ARogueSummon* Ally:Mode->Summons->GetPool())if(IsValid(Ally)&&Ally->IsActive())Hit(Ally);
}

void ARogueEnemy::ReleaseDunesAttack()
{
    DunesActiveRemaining=bDunesCharge?.6f:.32f;CompleteWarningCast(!bDunesProjectileCast);
    // Real impact flash is essential geometry, independent of optional effects.
    if(!bDunesProjectileCast)
        for(auto& Warning:AttackWarnings)if(auto* Sigil=Cast<ARogueWarningSigil>(Warning.Get()))Sigil->ShowActiveImpact();
    if(bDunesProjectileCast)
    {
        for(int32 I=0;I<DunesShotDirections.Num();++I)
        {
            const FVector Aim=DunesShotDirections[I];const float Bend=GetDunesVolleyBend(I);
            if(auto* Bolt=ARogueDunesBolt::Spawn(this,GetActorLocation()+Aim*(CollisionRadius+18.f),Aim,Bend,ContactDamage,DamageSource(Kind==SpearCommanderKind?TEXT("SunspearVolley"):TEXT("EmberWeave"))))DunesProjectiles.Add(Bolt);
        }
    }
    else
    {
        if(Kind==SandScorpionKind||Kind==ScorpionMinibossKind&&DunesAttack==0)
        {
            // Burrowing changes the render height during the tell; the emerge
            // point is captured, ground-clear, and never follows a late dodge.
            SetActorLocation(DunesEnd);
        }
        if(!bDunesCharge)DamageDunesVictims();
        if(Kind==TalosKind&&DunesAttack==2)
            for(TActorIterator<ARogueArena> Arena(GetWorld());Arena;++Arena)
                for(const auto& Footprint:DunesFootprints)Arena->BreakDunesColumnsAlongLine(Footprint.A,Footprint.B,Footprint.Radius);
    }
}

void ARogueEnemy::FinishDunesAttack()
{
    DunesActiveRemaining=0.f;
    if(++DunesStep<DunesStepCount){BeginDunesWarning(true);return;}
    for(auto& W:AttackWarnings)if(W.IsValid())W->Destroy();AttackWarnings.Reset();DunesFootprints.Reset();
    ++DunesPattern;
    if(Kind==TalosKind)bDunesPhasePatternComplete=true;
    DunesRecoveryRemaining=Kind==TalosKind?2.6f:Kind==ScorpionMinibossKind?1.65f:IsEliteKind(Kind)?1.35f:.65f;
    AttackCountdown=DunesRecoveryRemaining+(Kind==TalosKind?.4f:Kind==EmberLamiaKind?1.3f:.7f);
    if(DunesLateVariant!=ERogueDunesLateVariant::None)
    {DunesRecoveryRemaining=.9f;AttackCountdown=DunesRecoveryRemaining+2.1f;}
}

void ARogueEnemy::CancelDunesAttack()
{
    DunesActiveRemaining=0.f;DunesRecoveryRemaining=0.f;DunesStep=0;DunesStepCount=1;
    DunesFootprints.Reset();DunesHitVictims.Reset();DunesShotDirections.Reset();
    // Stop pending releases, but let already-fired shots finish their flight.
    // Run/victory cleanup owns removal of the independent projectile actors.
    DunesProjectiles.Reset();
    for(URogueArtSpriteComponent* Column:DunesColumns)if(IsValid(Column))Column->DestroyComponent();
    DunesColumns.Reset();DunesColumnSizes.Reset();DunesColumnLanes.Reset();DunesColumnSpans.Reset();
}

void ARogueEnemy::TickDunesAttack(float Dt,const FVector& ToHero,FVector& MoveDirection)
{
    MoveDirection=FVector::ZeroVector;bDunesMoving=false;
    DunesProjectiles.RemoveAll([](const TWeakObjectPtr<AActor>& P){return !P.IsValid()||P->IsActorBeingDestroyed();});
    if(ShieldBreakStaggerRemaining>0.f)return;
    if(DunesRecoveryRemaining>0.f){DunesRecoveryRemaining=FMath::Max(0.f,DunesRecoveryRemaining-Dt);return;}
    if(TelegraphRemaining>0.f)
    {TelegraphRemaining=FMath::Max(0.f,TelegraphRemaining-Dt);if(TelegraphRemaining<=0.f)ReleaseDunesAttack();return;}
    if(DunesActiveRemaining>0.f)
    {
        const float Step=FMath::Min(FMath::Max(0.f,Dt),DunesActiveRemaining);
        if(bDunesCharge)
        {
            const FVector From=GetActorLocation(),Target=FMath::Lerp(DunesOrigin,DunesEnd,1.f-(DunesActiveRemaining-Step)/.6f);
            const FVector To=ClipDunesLane(From,Target,CollisionRadius);SetActorLocation(To);
            // Restrict the captured warning to the actually swept head this tick.
            auto Full=DunesFootprints;DunesFootprints.Reset();FDunesFootprint F;F.Shape=1;F.A=From-DunesAim*CollisionRadius;F.B=To+DunesAim*CollisionRadius;F.Radius=CollisionRadius+18.f;
            DunesFootprints.Add(F);DamageDunesVictims();DunesFootprints=MoveTemp(Full);
            if(!To.Equals(Target,1.f))DunesActiveRemaining=Step;
        }
        DunesActiveRemaining=FMath::Max(0.f,DunesActiveRemaining-Step);
        if(DunesActiveRemaining<=0.f)FinishDunesAttack();return;
    }
    const bool Ranged=Kind==EmberLamiaKind||Kind==EliteLamiaKind||Kind==SpearCommanderKind;
    const float Range=Kind==TalosKind?850.f:Kind==BronzeGuardianKind?520.f:Ranged?650.f:Kind==ScorpionMinibossKind?500.f:Kind==SandScorpionKind||Kind==SandboundShadeKind||DunesLateVariant==ERogueDunesLateVariant::ArmoredVanguard?330.f:230.f;
    if(AttackCountdown<=0.f&&ToHero.SizeSquared2D()<=FMath::Square(Range)&&Mode->Hero->IsPointInCombatView(GetActorLocation(),25.f)&&
        Mode->TryBeginEnemyAttack(this,Kind==TalosKind?6.1f:Kind==EliteLamiaKind?3.8f:1.2f,IsEliteKind(Kind)||Kind==TalosKind))
    {BeginDunesWarning();return;}
    FVector Desired=ARogueArena::FindGroundSteeringTarget(GetActorLocation(),Mode->Hero->GetActorLocation(),CollisionRadius,this)-GetActorLocation();
    Desired=Desired.GetSafeNormal2D();
    if(Ranged&&ToHero.SizeSquared2D()<FMath::Square(340.f))Desired=-Desired;
    else if(Ranged&&ToHero.SizeSquared2D()<FMath::Square(500.f))Desired=FVector(-Desired.Y,Desired.X,0)*.4f;
    else if(Kind==SandScorpionKind&&ToHero.SizeSquared2D()<FMath::Square(500.f))Desired=Desired.RotateAngleAxis(GetUniqueID()%2?35.f:-35.f,FVector::UpVector);
    else if(Kind==TalosKind&&ToHero.SizeSquared2D()<FMath::Square(400.f))Desired=FVector::ZeroVector;
    if(!Desired.IsNearlyZero())
    {
        Desired=(Desired+Mode->GetEnemySeparation(this,GetActorLocation())*.8f).GetClampedToMaxSize(1.f);
        const FVector BeforeMove=GetActorLocation();
        SetActorLocation(ResolveEnemyMovement(BeforeMove,BeforeMove+Desired*MoveSpeed*(1.f-GetMovementSlow())*FMath::Min(.1f,Dt)));
        bDunesMoving=FVector::DistSquared2D(BeforeMove,GetActorLocation())>.01f;
        Sprite->SetWorldFacing(Desired);
    }
}

void ARogueEnemy::UpdateDunesArt(float Dt)
{
    if(!bDunesHasArt)return;
    const bool ContactSheet=Kind==2||Kind==7||Kind==11;
    if(ContactSheet&&(GetCloseMeleeVisualPhase()==0||bDead))
    {DunesArt->SetVisibility(false);Sprite->SetVisibility(true);return;}
    if(Kind==ShieldSkeletonKind)
    {bDunesMoving=FVector::DistSquared2D(GetActorLocation(),DunesPreviousVisualLocation)>.01f;DunesPreviousVisualLocation=GetActorLocation();}
    const bool Advance=!Mode||Mode->Phase==ERoguePhase::Playing||
        (bDead&&(Mode->Phase==ERoguePhase::Defeat||Mode->Phase==ERoguePhase::Victory));
    if(Advance)
    {
        DunesVisualAge+=FMath::Max(0.f,Dt);
        if(bDead)DunesDeathAge+=FMath::Max(0.f,Dt);
    }
    const auto* Sheet=RogueDunesAnimation::Sheet(DunesArtName);
    const int32 Pose=GetDunesVisualPose();
    const float NativeFacing=Sheet?Sheet->Frames[FMath::Clamp(Pose,0,Sheet->Count-1)].NativeFacing:1.f;
    const float Sign=(Sprite->GetRelativeScale3D().X<0.f?-1.f:1.f)*NativeFacing;
    const auto Region=RogueDunesAnimation::Region(DunesArtName,Pose);
    DunesArt->SetRelativeRotation(URogueArtSpriteComponent::BillboardRotation());
    DunesArt->SetRelativeScale3D(FVector(Sign*DunesArtSize.X/100.f,DunesArtSize.Y/100.f,1));
    if(LastDunesArtPose!=Pose){RogueDunesAnimation::ApplyFrame(DunesArt,DunesArtName,Pose);LastDunesArtPose=Pose;}
    FVector2D Anchor=Region.Anchor;if(Sign<0.f)Anchor.X=1.-Anchor.X;
    DunesArt->SetRelativeLocation(URogueArtSpriteComponent::AnchorOffset(DunesArtSize.X,DunesArtSize.Y,Anchor)+
        RogueWorldProjection::GroundClearanceOffset(DunesArtSize.Y,Anchor));
    // Authored anticipation is readable without painting every actor red.
    DunesArt->SetTint(IsDunesCoreExposed()?FLinearColor(1.1f,.9f,.68f):TelegraphRemaining>0.f?FLinearColor::White:Sprite->SpriteTint);
    // Share the hero/scenery body band. World position may cross thousands of
    // units before a rebase; it must never become a layer priority below ground.
    DunesArt->SetTranslucentSortPriority(0);
    const FVector Foot=GetActorLocation()+FVector(0,0,2),Center=DunesArt->Bounds.Origin;
    const auto* Settings=GetDefault<URendererSettings>();float SortOffset=0.f;
    if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortAlongAxis)
        SortOffset=FVector::DotProduct(Foot-Center,Settings->TranslucentSortAxis);
    else if(Settings->TranslucentSortPolicy==ETranslucentSortPolicy::SortByProjectedZ)
        SortOffset=FVector::DotProduct(Foot-Center,RogueWorldProjection::Forward());
    else
    {
        const auto* PC=UGameplayStatics::GetPlayerController(this,0);
        const FVector View=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():Foot+RogueWorldProjection::CameraLocation();
        SortOffset=(Foot-View).Size()-(Center-View).Size();
    }
    DunesArt->SetTranslucencySortDistanceOffset(SortOffset);
    DunesArt->SetVisibility(true);Sprite->SetVisibility(false);
    if(Kind==TalosKind&&DunesAttack==2&&DunesColumnLanes.Num()==DunesColumns.Num())
    {
        const float Progress=1.f-TelegraphRemaining/FMath::Max(.1f,DunesWindup);
        const float Fall=TelegraphRemaining>0.f?.08f*Progress+.92f*FMath::Clamp((Progress-.65f)/.35f,0.f,1.f):1.f;
        for(int32 I=0;I<DunesColumns.Num();++I)if(auto* Column=DunesColumns[I].Get())
        {
            if(!DunesFootprints.IsValidIndex(DunesColumnLanes[I]))continue;
            const auto& F=DunesFootprints[DunesColumnLanes[I]];const auto Span=DunesColumnSpans[I];
            const FVector Along=(F.B-F.A).GetSafeNormal2D();
            Column->SetWorldRotation(FQuat::Slerp(URogueArtSpriteComponent::BillboardRotation().Quaternion(),FRotator(0,Along.Rotation().Yaw-90.f,0).Quaternion(),Fall));
            const FVector2D Dimensions=DunesColumnSizes[I];const auto ColumnRegion=RogueDunesArt::Region(TEXT("DuneColumn"));
            const FVector Upright=URogueArtSpriteComponent::AnchorOffset(Dimensions.X,Dimensions.Y,ColumnRegion.Anchor)+RogueWorldProjection::GroundClearanceOffset(Dimensions.Y,ColumnRegion.Anchor);
            const FVector ColumnFoot=FMath::Lerp(F.A,F.B,Span.X+(1.-ColumnRegion.Anchor.Y)*(Span.Y-Span.X));
            const FVector Fallen=FMath::Lerp(F.A,F.B,(Span.X+Span.Y)*.5)+FVector(0,0,8);
            Column->SetWorldLocation(FMath::Lerp(ColumnFoot+Upright,Fallen,Fall));
            Column->SetTint(Fall>=1.f?FLinearColor(.6f,.48f,.32f):FLinearColor::White);
        }
    }
}
