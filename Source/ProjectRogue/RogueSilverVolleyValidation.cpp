#include "RogueChronicleValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueDivinity.h"
#include "Misc/FileHelper.h"

namespace RogueSilverVolleyAudit
{
struct FCase
{
    const TCHAR* Name;
    FName Character;
    TArray<ERogueRarity> History;
    ERogueRarity Offered;
    int32 BeforeBonus;
    int32 AfterBonus;
};
const TArray<FCase>& Cases()
{
    using Q=ERogueRarity;
    static const TArray<FCase> Values={
        {TEXT("01-Wolf-Unowned-Common"),TEXT("StyxWolf"),{},Q::Common,0,1},
        {TEXT("02-Wolf-Unowned-Unique"),TEXT("StyxWolf"),{},Q::Unique,0,2},
        {TEXT("03-Wolf-Common-Rank-One-To-Rare"),TEXT("StyxWolf"),{Q::Common},Q::Rare,1,2},
        {TEXT("04-Wolf-Two-Common-Ranks-To-Unique"),TEXT("StyxWolf"),{Q::Common,Q::Common},Q::Unique,2,4},
        {TEXT("05-Wolf-Max-Unique-To-Legendary"),TEXT("StyxWolf"),{Q::Common,Q::Common,Q::Unique},Q::Legendary,4,4},
        {TEXT("06-Archer-Unowned-Unique"),TEXT("Atalanta"),{},Q::Unique,0,2}
    };
    return Values;
}
bool AcquireHistory(ARogueGameMode* Game,int32 Index,ERogueRarity Quality)
{
    if(!Game->Divinity->IsEligible(Index)) return false;
    const int32 Rank=Game->BoonRank(Index);
    Game->BoonChoices={Index};Game->BoonChoiceRarities={Quality};Game->Phase=ERoguePhase::ChoosingBoon;
    Game->ChooseBoon(0);
    return Game->Phase==ERoguePhase::Playing&&Game->BoonRank(Index)==Rank+1;
}
}

// Subflag of the protected Pan harness, so startup, output paths, transient
// profiles, viewport/text checks and byte-for-byte file preservation are reused.
void URogueChronicleValidationSubsystem::TickSilverVolleyCards(float Dt,ARogueGameMode* G,ARogueHUD* H)
{
    const auto& Cases=RogueSilverVolleyAudit::Cases();
    if(!Cases.IsValidIndex(Stage-1)) {Finish();return;}
    const auto& Case=Cases[Stage-1];const FString Context=Case.Name;
    const int32 Silver=URogueDivinity::FindPower(TEXT("SilverVolley"));
    if(!bActionReady)
    {
        StartFixture(G,Case.Character);ClearCombatants(G);G->Level=20;
        G->Hero->SetActorLocation(FVector::ZeroVector);G->Hero->SetMoveInput(FVector2D::ZeroVector);
        Check(FMath::IsNearlyEqual(InterfaceScale,1.35f),TEXT("Silver Volley card audit uses 135 percent text"));
        Check(Silver!=INDEX_NONE&&G->Hero->Stats.ProjectileCount==1&&G->Divinity->GetSilverVolleyAttackBonus()==0,
            Context+TEXT(": fresh character begins with one attack and an empty acquisition ledger"));
        if(Silver==INDEX_NONE) {Finish();return;}
        for(int32 Rank=0;Rank<Case.History.Num();++Rank)
            Check(RogueSilverVolleyAudit::AcquireHistory(G,Silver,Case.History[Rank]),
                Context+TEXT(": actual history acquisition ")+FString::FromInt(Rank+1));
        Check(G->Divinity->GetSilverVolleyAttackBonus()==Case.BeforeBonus&&G->Hero->GetCombatStats().ProjectileCount==Case.BeforeBonus+1,
            Context+TEXT(": historical grants agree with the actual current attack count"));
        const int32 NextRank=FMath::Min(3,Case.History.Num()+1);
        Check(G->Divinity->PreviewSilverVolleyAttackBonus(NextRank,Case.Offered)==Case.AfterBonus,
            Context+TEXT(": preview preserves earlier grants and adds only the offered rank"));
        Check(G->Divinity->IsEligible(Silver),Context+TEXT(": displayed Silver Volley offer is actually eligible"));
        G->BoonChoices={Silver,URogueDivinity::FindPower(TEXT("Ricochet")),URogueDivinity::FindPower(TEXT("Farsight"))};
        G->BoonChoiceRarities={Case.Offered,ERogueRarity::Magic,ERogueRarity::Rare};G->Phase=ERoguePhase::ChoosingBoon;
        const bool Melee=G->Hero->IsMeleeWeapon();
        const FString Unit=Melee?TEXT("attacks per cycle"):TEXT("projectiles per volley");
        const FString Text=G->Divinity->DescribeChoice(0);
        const FString Transition=FString::Printf(TEXT("%d -> %d %s"),Case.BeforeBonus+1,Case.AfterBonus+1,*Unit);
        const int32 Gain=Case.AfterBonus-Case.BeforeBonus;
        const FString GainText=Gain==0?TEXT("Next: Rarity upgrade; attack count unchanged."):
            FString::Printf(TEXT("Next: +%d %s%s this rank."),Gain,Melee?TEXT("melee attack"):TEXT("projectile"),Gain==1?TEXT(""):TEXT("s"));
        Check(Text.Contains(Transition)&&Text.Contains(GainText),Context+TEXT(": rendered description states the truthful gain and total transition"));
        const FString CurrentUnit=Case.BeforeBonus==0?(Melee?TEXT("attack per cycle"):TEXT("projectile per volley")):Unit;
        Check(Text.Contains(FString::Printf(TEXT("Now: %d %s"),Case.BeforeBonus+1,*CurrentUnit)),
            Context+TEXT(": card declares the actual current total"));
        const FString Damage=FString::Printf(TEXT("+%.0f%% %s"),3.f*NextRank*URogueDivinity::QualityMultiplier(Case.Offered),
            Melee?TEXT("basic attack damage"):TEXT("projectile damage"));
        Check(Text.Contains(Damage),Context+TEXT(": damage quality improvement remains visible alongside count"));
        Check(FFileHelper::SaveStringToFile(Text,*(OutputFolder/(Context+TEXT(".txt"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),
            Context+TEXT(": exact authoritative card text exported for review"));
        G->AnnouncementRemaining=0;H->GiftFocus=0;H->bGiftKeyboardFocus=true;
        bActionReady=true;Settle();return;
    }
    if(!Shot(Context+TEXT(".png"))) return;
    Check(Click(H,TEXT("Boon0")),Context+TEXT(": complete Silver Volley card accepts its actual rendered click"));
    Check(G->Phase==ERoguePhase::Playing&&G->Divinity->GetSilverVolleyAttackBonus()==Case.AfterBonus&&
        G->Hero->GetCombatStats().ProjectileCount==Case.AfterBonus+1&&G->BoonRank(Silver)==FMath::Min(3,Case.History.Num()+1),
        Context+TEXT(": acquired outcome matches the advertised rank and final attack count"));
    Check(G->Divinity->GetRarity(TEXT("SilverVolley"))==Case.Offered,
        Context+TEXT(": actual acquisition records the displayed rarity"));
    Advance();
}
