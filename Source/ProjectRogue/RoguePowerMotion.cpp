#include "RogueDivinity.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueArena.h"
#include "RogueVFX.h"
#include "RogueRunReport.h"
#include "RogueHealingBalance.h"

namespace
{
FName PartKey(FName Key,int32 Index){return FName(*FString::Printf(TEXT("%s.%d"),*Key.ToString(),Index));}
FVector StraightGround(const UObject* Context,const FVector& From,const FVector& To,float Radius)
{
    const FVector Direction=(To-From).GetSafeNormal2D();
    const float Distance=FVector::Dist2D(From,To),SafeRadius=FMath::Max(1.f,Radius);
    const float ClearCenter=FMath::Clamp(ARogueHero::GetClearMeleeReach(Context,From,Direction,Distance+SafeRadius,SafeRadius)-SafeRadius,0.f,Distance);
    return From+Direction*ClearCenter;
}
}

void URogueDivinity::BeginMotionPower(FName Id,FVector Origin,FVector End,float Radius,float Damage,float Slow,float Bleed)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing)return;
    FMotionPower C;C.Id=Id;C.Origin=C.Position=Origin;C.End=End;C.Radius=Radius;C.Damage=Damage;C.Slow=Slow;C.Bleed=Bleed;
    C.VisualKey=FName(*FString::Printf(TEXT("PowerMotion.%u"),++MotionSequence));
    const float SpeedBonus=1.f+GetPowerUpgradeValue(Id,TEXT("Speed"));
    if(Id==TEXT("TidalWave")||Id==TEXT("Riptide"))
    {
        C.Speed=(Id==TEXT("Riptide")?700.f:500.f)*SpeedBonus;
        C.Duration=FMath::Max(.05f,float(FVector::Dist2D(Origin,End))/C.Speed);
    }
    else if(Id==TEXT("StaticField")){C.Speed=160.f*SpeedBonus;C.Duration=3.f;C.NextPulse=.35f;}
    else if(Id==TEXT("EternalWinter")){C.Duration=2.4f;C.Position=Mode->Hero->GetActorLocation();}
    else if(Id==TEXT("BloodNova"))C.Duration=.45f;
    else if(Id==TEXT("Retaliation"))C.Duration=.10f;
    else if(Id==TEXT("Deluge")){C.Duration=.95f;C.NextPulse=.3f;}
    else if(Id==TEXT("StolenTime"))C.Duration=3.f;
    else if(Id==TEXT("SacredGround"))C.Duration=1.6f;
    else if(Id==TEXT("IonSparks")){C.Speed=900.f*SpeedBonus;C.Duration=FMath::Max(.06f,float(FVector::Dist2D(Origin,End))/C.Speed);}
    MotionPowers.Add(MoveTemp(C));
}

void URogueDivinity::FinishMotionPower(FMotionPower& C)
{
    // Follow-up geometry is captured at the end of the committed cast. Offensive
    // phases never repeat once-per-cast healing, guarding or named Echo grants.
    const int32 First=EvolutionEvents.Num();
    const float RootDamage=C.Damage*GetPowerDamageMultiplier(C.Id);
    OnEvolutionPulse(C.Id,C.End,C.Radius,RootDamage,C.Slow,
        C.Bleed*GetPowerDamageMultiplier(C.Id),false,C.Hits.Num(),C.BleedingTargets);
    CaptureEvolutionEchoes(First,C.CapturedDamage,RootDamage);
}

void URogueDivinity::TickMotionPowers(float Dt)
{
    if(!Mode||!Mode->Hero||Mode->Phase!=ERoguePhase::Playing||Dt<=0.f)return;
    // Callbacks may add new casts. Detach this frame's batch so reallocation or
    // re-entrant damage cannot invalidate the cast currently being resolved.
    TArray<FMotionPower> Batch=MoveTemp(MotionPowers);MotionPowers.Reset();
    for(auto& C:Batch)
    {
        if(Mode->Phase!=ERoguePhase::Playing)
        {
            if(Mode->Phase==ERoguePhase::ChoosingBoon||Mode->Phase==ERoguePhase::Paused)MotionPowers.Add(MoveTemp(C));
            continue;
        }
        if(C.Age<=0.f&&AscensionRuntime.Begin(this,C.Id,C.Origin,C.End,C.Radius,C.Damage,C.Slow,C.Bleed,false,C.Target.Get()))continue;
        const float PreviousAge=C.Age;C.Age+=Dt;
        const FVector Hero=Mode->Hero->GetActorLocation();
        const float Area=Mode->Hero->Stats.AreaMultiplier*GetPowerAreaMultiplier(C.Id);
        bool Done=false;
        auto Visual=[&](int32 Part,FVector Position,FVector2D Size,FVector Direction,int32 Row=0,float Opacity=.8f)
        {ARogueVFXSystem::SetPowerPersistent(Mode,PartKey(C.VisualKey,Part),C.Id,Position,Size,Direction,true,Row,Opacity);};
        auto Deliver=[&](FVector Position,float Radius,bool Final=false,FVector From=FVector::ZeroVector,bool Swept=false)
        {
            FPulseDelivery D;D.Hits=&C.Hits;D.CapturedDamage=&C.CapturedDamage;D.BleedingTargets=&C.BleedingTargets;D.bFinish=false;D.bVisual=Final;
            D.bSwept=Swept;D.PathStart=From;D.PathEnd=Position;
            Pulse(Position,Radius,C.Damage,C.Id,C.Slow,C.Bleed,false,C.bAllowEcho,&D);
        };
        if(C.Id==TEXT("TidalWave")||C.Id==TEXT("Riptide"))
        {
            const FVector Before=C.Position;
            const FVector Wanted=FMath::Lerp(C.Origin,C.End,FMath::Min(1.f,C.Age/C.Duration));
            C.Position=StraightGround(Mode,Before,Wanted,8.f);
            Done=C.Age>=C.Duration||FVector::DistSquared2D(Wanted,C.Position)>4.f;
            Deliver(C.Position,C.Radius,false,Before,true);
            const FVector Direction=(C.End-C.Origin).GetSafeNormal2D();
            // Multiple independently animated pieces form a broad crest. Riptide
            // retains a narrow leading lance instead of drawing another wave.
            const FVector Side(-Direction.Y,Direction.X,0.f);
            const int32 Pieces=C.Id==TEXT("TidalWave")?3:1;
            for(int32 I=0;I<Pieces;++I)
                Visual(I,C.Position+Side*((I-(Pieces-1)*.5f)*C.Radius*.65f*Area),
                    FVector2D(C.Id==TEXT("TidalWave")?C.Radius*Area:110.f,C.Radius*Area*2.f/Pieces),Direction,0);
            if(Done){C.End=C.Position;Deliver(C.End,C.Radius,true);FinishMotionPower(C);}
        }
        else if(C.Id==TEXT("StaticField"))
        {
            const FVector Direction=(C.End-C.Origin).GetSafeNormal2D();
            const FVector Wanted=C.Position+Direction*C.Speed*FMath::Min(Dt,FMath::Max(0.f,C.Duration-PreviousAge));
            C.Position=StraightGround(Mode,C.Position,Wanted,12.f);
            Visual(0,C.Position,FVector2D(60.f),Direction,0);
            while(Mode->Phase==ERoguePhase::Playing&&C.NextPulse<=FMath::Min(C.Age,C.Duration)+KINDA_SMALL_NUMBER)
            {
                // Pulse center belongs to its emission time, including long frames.
                const FVector PulseCenter=StraightGround(Mode,C.Origin,C.Origin+Direction*C.Speed*C.NextPulse,12.f);
                FPulseDelivery D;Pulse(PulseCenter,C.Radius,C.Damage,C.Id,C.Slow,0.f,false,true,&D);
                C.NextPulse+=GetPowerInterval(C.Id,1.f);
            }
            // A menu can interrupt catch-up after an emitted pulse. Retain the
            // core until every pulse due within its lifetime has been delivered.
            Done=C.Age>=C.Duration&&C.NextPulse>C.Duration+KINDA_SMALL_NUMBER;
        }
        else if(C.Id==TEXT("BloodNova"))
        {
            const float Radius=C.Radius*FMath::Clamp(C.Age/C.Duration,0.f,1.f);
            Deliver(C.Origin,Radius);
            for(int32 I=0;I<6;++I)
            {
                const FVector Out=FVector::ForwardVector.RotateAngleAxis(I*60.f,FVector::UpVector);
                Visual(I,C.Origin+Out*Radius*Area,FVector2D(65.f,45.f),Out,0,.75f);
            }
            Done=C.Age>=C.Duration;if(Done){C.End=C.Origin;FinishMotionPower(C);}
        }
        else if(C.Id==TEXT("EternalWinter"))
        {
            if(!C.bReleased)
            {
                const float MoveSpeed=FVector::Dist2D(Hero,C.Position)/Dt;C.Position=Hero;
                if(MoveSpeed>25.f)C.bWasMoving=true;
                const bool Stop=C.bWasMoving&&MoveSpeed<8.f&&C.Age>=.6f;
                const bool Stationary=!C.bWasMoving&&C.Age>=1.1f;
                const float Growth=FMath::Clamp(C.Age/2.4f,0.f,1.f);
                for(int32 I=0;I<3;++I)
                {
                    const FVector Out=FVector::ForwardVector.RotateAngleAxis(I*120.f+C.Age*90.f,FVector::UpVector);
                    Visual(I,Hero+Out*(38.f+38.f*Growth)+FVector(0,0,28.f),FVector2D(30.f+32.f*Growth),Out,3);
                }
                if(Stop||Stationary||C.Age>=2.4f)
                {
                    C.bReleased=true;C.Origin=Hero;C.Age=0.f;C.Duration=.42f;
                    const auto* Target=Mode->FindNearestEnemy(Hero,950.f);
                    const FVector Desired=Target?Target->GetActorLocation():Hero+Mode->Hero->GetAimDirection()*220.f;
                    C.End=StraightGround(Mode,Hero,Desired,8.f);
                }
            }
            else
            {
                const float T=FMath::Clamp(C.Age/C.Duration,0.f,1.f);
                C.Position=FMath::Lerp(C.Origin,C.End,T);
                for(int32 I=0;I<3;++I)
                {
                    const FVector Offset=FVector::ForwardVector.RotateAngleAxis(I*120.f,FVector::UpVector)*45.f*(1.f-T);
                    Visual(I,C.Position+Offset+FVector(0,0,70.f*(1.f-T)),FVector2D(58.f),(C.End-C.Origin).GetSafeNormal2D(),3);
                }
                if(T>=1.f){Deliver(C.End,C.Radius,true);FinishMotionPower(C);Done=true;}
            }
        }
        else if(C.Id==TEXT("Deluge"))
        {
            const FVector Direction=(C.End-C.Origin).GetSafeNormal2D();const FVector Side(-Direction.Y,Direction.X,0.f);
            // Three separate captured landings. A creature receives one landing
            // per salvo; overlapping art cannot silently triple its damage.
            while(C.Step<3&&C.Age>=.3f+C.Step*.25f)
            {
                const FVector Land=StraightGround(Mode,C.Origin,C.End+Side*((C.Step-1)*180.f),8.f);
                Deliver(Land,C.Radius,true);
                ARogueVFXSystem::SetPowerPersistent(Mode,PartKey(C.VisualKey,C.Step),C.Id,Land,FVector2D(1),Direction,false);
                ++C.Step;
            }
            for(int32 I=C.Step;I<3;++I)
            {
                const FVector Land=StraightGround(Mode,C.Origin,C.End+Side*((I-1)*180.f),8.f);
                const float Remaining=FMath::Max(0.f,.3f+I*.25f-C.Age);
                Visual(I,Land+FVector(0,0,Remaining*350.f),FVector2D(38.f,95.f),FVector::ForwardVector,0,.8f);
            }
            Done=C.Step==3;if(Done)FinishMotionPower(C);
        }
        else if(C.Id==TEXT("StolenTime"))
        {
            const bool Armed=C.Age>=.45f;
            Visual(0,C.End,FVector2D(95.f),FVector::ForwardVector,2,Armed?.8f:.35f);
            const bool Touch=Armed&&FVector::DistSquared2D(Hero,C.End)<=FMath::Square(55.f);
            Done=Touch||C.Age>=C.Duration;
            if(Done){if(Touch)C.Damage*=2.f;Deliver(C.End,C.Radius,true);FinishMotionPower(C);}
        }
        else if(C.Id==TEXT("SacredGround"))
        {
            Visual(0,C.Origin,FVector2D(C.Radius*Area*2.f),FVector::ForwardVector,2,.35f);
            if(!C.bReleased&&C.Age>=.15f)
            {C.bReleased=true;Deliver(C.Origin,C.Radius,true);C.End=C.Origin;FinishMotionPower(C);}
            Done=C.Age>=C.Duration;
        }
        else if(C.Id==TEXT("Retaliation"))
        {
            for(int32 I=0;I<2;++I)Visual(I,C.Origin+FVector(0,(I?1:-1)*C.Radius*.45f*C.Age/C.Duration,10),FVector2D(80,45),FVector::ForwardVector,3);
            Done=C.Age>=C.Duration;if(Done){Deliver(C.Origin,C.Radius,true);C.End=C.Origin;FinishMotionPower(C);}
        }
        else if(C.Id==TEXT("IonSparks"))
        {
            if(C.Age>=0.f)
            {
                const FVector Wanted=FMath::Lerp(C.Origin,C.End,FMath::Clamp(C.Age/C.Duration,0.f,1.f));
                C.Position=StraightGround(Mode,C.Position,Wanted,4.f);
                const bool Blocked=FVector::DistSquared2D(Wanted,C.Position)>.01f;
                Visual(0,C.Position,FVector2D(44.f,28.f),(C.End-C.Origin).GetSafeNormal2D());
                Done=Blocked||C.Age>=C.Duration;
                if(Done&&!Blocked&&C.Target.IsValid()&&!C.Target->bDead&&FVector::DistSquared2D(C.End,C.Target->GetActorLocation())<=FMath::Square(65.f+C.Target->CollisionRadius)&&
                    ARogueHero::HasClearMeleePath(Mode,C.Origin,C.End,4.f)&&ARogueHero::HasClearMeleePath(Mode,C.End,C.Target->GetActorLocation(),4.f))
                {
                    Strike(C.Target.Get(),C.Damage,C.Id,C.bAllowEcho);
                    if(C.SourceTarget.IsValid()&&!C.SourceTarget->bDead&&HasEvolution(C.Id,TEXT("Grounding")))
                    {FRogueStatusPayload Status;Status.Effect=ERogueStatusEffect::Electrified;Status.Magnitude=.15f;Status.Duration=3.f;C.SourceTarget->ApplyStatus(Status,URogueRunReport::PowerSource(C.Id));}
                    if(Mode->Phase==ERoguePhase::Playing&&C.NextTarget.IsValid()&&!C.NextTarget->bDead)
                    {
                        BeginMotionPower(C.Id,C.End,C.NextTarget->GetActorLocation(),24.f,C.Damage*.5f);
                        auto& Next=MotionPowers.Last();Next.Target=C.NextTarget;Next.bAllowEcho=false;
                    }
                }
            }
        }
        else if(C.Id==TEXT("OlympianTempest"))
        {
            Done=C.Age>=C.Duration;
            if(Done&&C.Target.IsValid()&&!C.Target->bDead)
            {
                auto* E=C.Target.Get();Strike(E,C.Damage,C.Id);
                if(HasEvolution(C.Id,TEXT("StormFocus")))QueueEvolutionStrike(C.Id,E,.4f,C.Damage*GetPowerDamageMultiplier(C.Id)*Mode->Hero->Stats.GetEchoDamageMultiplier(),true);
                if(!E->bDead&&HasEvolution(C.Id,TEXT("StormBrand")))
                {FRogueStatusPayload Status;Status.Effect=ERogueStatusEffect::Electrified;Status.Magnitude=.15f;Status.Duration=3.f;E->ApplyStatus(Status,URogueRunReport::PowerSource(C.Id));}
            }
        }
        else Done=true;
        const bool Suspended=Mode->Phase==ERoguePhase::ChoosingBoon||Mode->Phase==ERoguePhase::Paused;
        // A completed cast is consumed even if its hit opened a menu. Retaining
        // it would repeat terminal damage or named Echo grants after resume.
        if(Done||(!Suspended&&Mode->Phase!=ERoguePhase::Playing))
        {
            for(int32 I=0;I<6;++I)ARogueVFXSystem::SetPowerPersistent(Mode,PartKey(C.VisualKey,I),C.Id,C.Position,FVector2D(1),FVector::ForwardVector,false);
        }
        else MotionPowers.Add(MoveTemp(C));
    }
}
