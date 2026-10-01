#include "RogueExperience.h"
#include "RogueEnemy.h"
#include <cmath>

const TArray<FRogueExperienceTier>& RogueExperience::GetTiers()
{
    static const TArray<FRogueExperienceTier> Tiers = {
        // One small silhouette and one size. Only tint identifies the XP tier.
        {1, TEXT("Styx Glimmer"), FLinearColor(.32f,1.25f,1.10f), 35.f,40.f,{48,316,209,703}},
        {3, TEXT("Azure Shard"), FLinearColor(.28f,.64f,1.5f), 35.f,40.f,{48,316,209,703}},
        {8, TEXT("Violet Cluster"), FLinearColor(.94f,.42f,1.4f), 35.f,40.f,{48,316,209,703}},
        {25,TEXT("Amber Prism"), FLinearColor(1.4f,.89f,.25f), 35.f,40.f,{48,316,209,703}},
        {75,TEXT("Crimson Nexus"), FLinearColor(1.45f,.28f,.38f), 35.f,40.f,{48,316,209,703}}
    };
    return Tiers;
}

const TArray<FRogueExperienceWeight>& RogueExperience::GetWeights(int32 EnemyKind)
{
    // Every ordinary kill still leaves a crystal. Rare larger crystals add only
    // 13.05 percent expected XP; elite expected XP remains within 1 percent of 12.
    static const TArray<FRogueExperienceWeight> Ordinary={{1,9540},{3,400},{8,55},{25,5},{75,0}};
    static const TArray<FRogueExperienceWeight> Elite={{1,0},{3,1000},{8,6900},{25,1900},{75,200}};
    static const TArray<FRogueExperienceWeight> Boss={{1,0},{3,0},{8,0},{25,6500},{75,3500}};
    if (EnemyKind == 5 || EnemyKind == ARogueEnemy::TalosKind || EnemyKind==ARogueEnemy::AeacusKind) return Boss;
    return ARogueEnemy::IsEliteKind(EnemyKind) ? Elite : Ordinary;
}

int32 RogueExperience::TierIndexForAmount(int64 Amount)
{
    const auto& Tiers = GetTiers();
    for (int32 Index = Tiers.Num() - 1; Index > 0; --Index)
        if (Amount >= Tiers[Index].Amount) return Index;
    return 0;
}

int32 RogueExperience::RollAmount(FRandomStream& Random, int32 EnemyKind)
{
    const auto& Weights = GetWeights(EnemyKind);
    int32 Total = 0;
    for (const auto& Entry : Weights) Total += FMath::Max(0,Entry.Weight);
    if (Total <= 0) return 1;
    int32 Roll = Random.RandRange(1,Total);
    for (const auto& Entry : Weights)
    {
        Roll -= FMath::Max(0,Entry.Weight);
        if (Roll <= 0) return Entry.Amount;
    }
    return 1;
}

double RogueExperience::ExpectedAmount(int32 EnemyKind)
{
    double Weighted = 0.0, Total = 0.0;
    for (const auto& Entry : GetWeights(EnemyKind))
    {
        Weighted += Entry.Amount * FMath::Max(0,Entry.Weight);
        Total += FMath::Max(0,Entry.Weight);
    }
    return Total > 0.0 ? Weighted / Total : 1.0;
}

bool RogueExperience::TryScaleCredit(int64 Amount,double Multiplier,double Fraction,int64& OutWhole,double& OutFraction)
{
    if(Amount<=0||!std::isfinite(Multiplier)||Multiplier<0||!std::isfinite(Fraction)||Fraction < -1.e-6||Fraction>=1)return false;
    int Exponent=0;
    const uint64 Mantissa=uint64(std::ldexp(std::frexp(Multiplier,&Exponent),53));
    // Portable 64 x 53 -> 128 multiplication. Converting the entire raw amount to double would
    // discard low XP bits above 2^53; these four 32-bit limbs keep them until fractional scaling.
    const uint64 A0=uint32(Amount),A1=uint64(Amount)>>32,B0=uint32(Mantissa),B1=Mantissa>>32;
    const uint64 P0=A0*B0,T=A1*B0+(P0>>32),Middle=(T&0xffffffffULL)+A0*B1;
    const uint64 High=A1*B1+(T>>32)+(Middle>>32),Low=(Middle<<32)|(P0&0xffffffffULL);
    const int Shift=53-Exponent;
    uint64 Whole=0;double Remainder=0;
    if(!Mantissa) { Whole=0; }
    else if(Shift<=0)
    {
        if(High||Shift<=-63||Low>(uint64(MAX_int64)>>(-Shift)))return false;
        Whole=Low<<(-Shift);
    }
    else if(Shift<64)
    {
        if(High>>Shift)return false;
        Whole=(High<<(64-Shift))|(Low>>Shift);
        Remainder=std::ldexp(double(Low&((uint64(1)<<Shift)-1)),-Shift);
    }
    else if(Shift==64) { Whole=High;Remainder=std::ldexp(double(Low),-64); }
    else if(Shift<128)
    {
        Whole=High>>(Shift-64);
        Remainder=std::ldexp(double(High&((uint64(1)<<(Shift-64))-1)),64-Shift)+std::ldexp(double(Low),-Shift);
    }
    else Remainder=std::ldexp(double(High),64-Shift)+std::ldexp(double(Low),-Shift);
    if(Whole>uint64(MAX_int64))return false;
    Remainder+=Fraction;
    // Preserve the existing tiny rounding tolerance used by repeated fractional awards.
    const int32 Carry=int32(std::floor(Remainder+1.e-7));
    if(Carry>0&&Whole>uint64(MAX_int64)-uint64(Carry))return false;
    if(Carry<0&&Whole<uint64(-Carry))return false;
    OutWhole=int64(Whole)+Carry;OutFraction=Remainder-Carry;
    return true;
}
