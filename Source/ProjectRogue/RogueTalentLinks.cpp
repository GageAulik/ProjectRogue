#include "RogueTalentLinks.h"
#include "RogueProgression.h"

bool RogueTalentLinks::CrossesNode(FVector2D A,FVector2D B,FVector2D Center,float HalfSize)
{
    const FVector2D Low=Center-FVector2D(HalfSize),High=Center+FVector2D(HalfSize);
    if(FMath::IsNearlyEqual(A.X,B.X))
        return A.X>Low.X&&A.X<High.X&&FMath::Max(A.Y,B.Y)>Low.Y&&FMath::Min(A.Y,B.Y)<High.Y;
    return A.Y>Low.Y&&A.Y<High.Y&&FMath::Max(A.X,B.X)>Low.X&&FMath::Min(A.X,B.X)<High.X;
}

const TArray<FRogueTalentLink>& RogueTalentLinks::ForCharacter(FName Character)
{
    static TMap<FName,TArray<FRogueTalentLink>> Cache;
    if(const auto* Found=Cache.Find(Character)) return *Found;
    const auto& Talents=URogueProgression::GetTalents();
    TArray<FRogueTalentLink> Links;
    for(int32 Child=0;Child<Talents.Num();++Child)
    {
        if(Talents[Child].CharacterId!=Character) continue;
        for(FName ParentId:Talents[Child].PrerequisiteIds)
        {
            const int32 Parent=URogueProgression::FindTalentIndex(ParentId);
            if(!Talents.IsValidIndex(Parent)||Talents[Parent].CharacterId!=Character) continue;
            const FVector2D P=Talents[Parent].GraphPosition*.5,C=Talents[Child].GraphPosition*.5;
            // Arrows occupy authored empty cells. Never invent elbows or rails
            // to connect unrelated talents when a layout is malformed.
            if(!ensureMsgf(FMath::IsNearlyEqual(P.X,C.X)&&C.Y>P.Y+60,
                TEXT("Talent prerequisite must point down through an empty cell: %s -> %s"),
                *ParentId.ToString(),*Talents[Child].Id.ToString())) continue;
            FRogueTalentLink Link;Link.Parent=Parent;Link.Child=Child;
            Link.Points={P+FVector2D(0,30),C-FVector2D(0,30)};
            Links.Add(MoveTemp(Link));
        }
    }
    return Cache.Add(Character,MoveTemp(Links));
}
