#include "RogueEnemyFormations.h"
#include "RogueEnemy.h"
#include "RogueGameMode.h"
#include "RogueArena.h"

namespace
{
    // Contact skin is smaller than one art pixel. It prevents numeric re-entry without
    // adding a separate wall between formation members.
    constexpr float Skin=.1f;
    bool CircleHit(FVector From,FVector To,FVector Center,float Radius,float& Time,FVector& Normal)
    {
        FVector Delta=To-From;Delta.Z=0.f;
        FVector Offset=From-Center;Offset.Z=0.f;
        const double A=Delta.SizeSquared2D();
        if(A<1.e-12)return false;
        const double C=Offset.SizeSquared2D()-FMath::Square(Radius);
        const double B=FVector::DotProduct(Offset,Delta);
        // An existing overlap can always be escaped outward or tangentially. Never
        // teleport the hero while resolving terrain or a moving shield beside them.
        if(C<=.001)
        {
            if(B>=-1.e-6)return false;
            Time=0.f;Normal=Offset.GetSafeNormal2D();
            if(Normal.IsNearlyZero())Normal=-Delta.GetSafeNormal2D();
            return true;
        }
        if(B>=0.)return false;
        const double Discriminant=B*B-A*C;
        if(Discriminant<=0.)return false;
        const double T=(-B-FMath::Sqrt(Discriminant))/A;
        if(T<0.||T>1.)return false;
        Time=float(T);Normal=(Offset+Delta*T).GetSafeNormal2D();return true;
    }
}

FVector RogueEnemyFormations::StopBeforeCircle(FVector From,FVector To,FVector Center,float Radius)
{
    float Time=1.f;FVector Normal;
    if(!CircleHit(From,To,Center,Radius+Skin,Time,Normal))return To;
    return FMath::Lerp(From,To,Time);
}

FVector RogueEnemyFormations::ResolvePlayerShieldMovement(ARogueGameMode* Mode,FVector From,FVector To,float PlayerRadius,bool bSlide)
{
    if(!Mode)return To;
    FVector Position=From,Remaining=To-From;
    for(int32 Pass=0;Pass<6&&!Remaining.IsNearlyZero(.001f);++Pass)
    {
        float Earliest=1.f;FVector HitNormal=FVector::ZeroVector;bool bHit=false;
        for(const ARogueEnemy* Enemy:Mode->Enemies)
        {
            if(!IsValid(Enemy)||!Enemy->BlocksPlayerMovement())continue;
            float Time=1.f;FVector Normal;
            if(CircleHit(Position,Position+Remaining,Enemy->GetActorLocation(),PlayerRadius+Enemy->CollisionRadius+Skin,Time,Normal)&&Time<=Earliest)
            {Earliest=Time;HitNormal=Normal;bHit=true;}
        }
        Position+=Remaining*Earliest;
        if(!bHit||!bSlide)break;
        Remaining*=1.f-Earliest;
        Remaining-=HitNormal*FMath::Min(0.,FVector::DotProduct(Remaining,HitNormal));
        // Sliding must obey the same ground/prop collision as ordinary movement.
        Remaining=ARogueArena::ResolveMovement(Position,Position+Remaining,PlayerRadius,Mode)-Position;
    }
    return Position;
}
