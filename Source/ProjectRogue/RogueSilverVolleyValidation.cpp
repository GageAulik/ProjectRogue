#include "RogueChronicleValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueHUD.h"
#include "RogueDivinity.h"
#include "RogueWeaponBalance.h"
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
        {TEXT("02-Wolf-Unowned-Unique"),TEXT("StyxWolf"),{},Q::Unique,0,1},
        {TEXT("03-Wolf-Common-Rank-One-To-Rare"),TEXT("StyxWolf"),{Q::Common},Q::Rare,1,1},
        {TEXT("04-Wolf-Two-Common-Ranks-To-Unique"),TEXT("StyxWolf"),{Q::Common,Q::Common},Q::Unique,1,1},
        {TEXT("05-Wolf-Max-Unique-To-Legendary"),TEXT("StyxWolf"),{Q::Common,Q::Common,Q::Unique},Q::Legendary,1,1},
        {TEXT("06-Archer-Unowned-Unique"),TEXT("Atalanta"),{},Q::Unique,0,1}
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
        Check(Silver!=INDEX_NONE&&!G->Hero->Stats.bBasicAttackEcho&&G->Divinity->GetSilverVolleyAttackBonus()==0,
            Context+TEXT(": fresh character begins without a basic-attack Echo"));
        if(Silver==INDEX_NONE) {Finish();return;}
        for(int32 Rank=0;Rank<Case.History.Num();++Rank)
            Check(RogueSilverVolleyAudit::AcquireHistory(G,Silver,Case.History[Rank]),
                Context+TEXT(": actual history acquisition ")+FString::FromInt(Rank+1));
        Check(G->Divinity->GetSilverVolleyAttackBonus()==Case.BeforeBonus&&G->Hero->GetCombatStats().bBasicAttackEcho==(Case.BeforeBonus>0),
            Context+TEXT(": historical grants agree with the actual one-Echo enablement"));
        const int32 NextRank=FMath::Min(3,Case.History.Num()+1);
        Check(G->Divinity->PreviewSilverVolleyAttackBonus(NextRank,Case.Offered)==Case.AfterBonus,
            Context+TEXT(": preview preserves earlier grants and adds only the offered rank"));
        Check(G->Divinity->IsEligible(Silver),Context+TEXT(": displayed Silver Volley offer is actually eligible"));
        G->BoonChoices={Silver,URogueDivinity::FindPower(TEXT("Ricochet")),URogueDivinity::FindPower(TEXT("Farsight"))};
        G->BoonChoiceRarities={Case.Offered,ERogueRarity::Magic,ERogueRarity::Rare};G->Phase=ERoguePhase::ChoosingBoon;
        const FString Text=G->Divinity->DescribeChoice(0);
        const float CurrentValue=Case.History.Num()*URogueDivinity::QualityMultiplier(G->Divinity->GetRarity(TEXT("SilverVolley")));
        const float NextValue=NextRank*URogueDivinity::QualityMultiplier(Case.Offered);
        const float CurrentDamage=100.f*G->Hero->GetCombatStats().GetEchoDamageMultiplier();
        const float NextDamage=CurrentDamage+100.f*(RogueWeaponBalance::SecondaryDamage(NextValue)-RogueWeaponBalance::SecondaryDamage(CurrentValue));
        const FString Intent=Case.BeforeBonus?TEXT("Increase Echo damage."):TEXT("Your basic attacks now Echo once.");
        const FString Now=Case.BeforeBonus?FString::Printf(TEXT("Now: One basic-attack Echo at %.0f%% damage"),CurrentDamage):TEXT("Now: No basic-attack Echo");
        Check(Text.Contains(Intent),Context+TEXT(": acquisition and upgrade intent is explicit"));
        Check(Text.Contains(Now),Context+TEXT(": actual current Echo state is visible"));
        Check(Text.Contains(FString::Printf(TEXT("Next: One basic-attack Echo at %.0f%% damage"),NextDamage)),Context+TEXT(": next Echo damage is visible"));
        Check(Text.Contains(TEXT("Echoes never create another Echo"))&&!Text.Contains(TEXT("projectiles per volley")),Context+TEXT(": the one-Echo non-recursion rule replaces projectile-count language"));
        Check(FFileHelper::SaveStringToFile(Text,*(OutputFolder/(Context+TEXT(".txt"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),
            Context+TEXT(": exact authoritative card text exported for review"));
        G->AnnouncementRemaining=0;H->GiftFocus=0;H->bGiftKeyboardFocus=true;
        bActionReady=true;Settle();return;
    }
    if(!Shot(Context+TEXT(".png"))) return;
    Check(Click(H,TEXT("Boon0")),Context+TEXT(": complete Silver Volley card accepts its actual rendered click"));
    Check(G->Phase==ERoguePhase::Playing&&G->Divinity->GetSilverVolleyAttackBonus()==Case.AfterBonus&&
        G->Hero->GetCombatStats().bBasicAttackEcho&&G->BoonRank(Silver)==FMath::Min(3,Case.History.Num()+1),
        Context+TEXT(": acquired outcome matches the advertised rank and one-Echo state"));
    Check(G->Divinity->GetRarity(TEXT("SilverVolley"))==Case.Offered,
        Context+TEXT(": actual acquisition records the displayed rarity"));
    Advance();
}
