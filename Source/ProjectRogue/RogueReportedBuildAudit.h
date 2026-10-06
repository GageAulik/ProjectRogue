#pragma once
#if WITH_DEV_AUTOMATION_TESTS
#include "RogueEvolutionMaxBuildAudit.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"

namespace RogueReportedBuildAudit
{
inline bool Build(ARogueGameMode* M,FName Parent,RogueEvolutionMaxAudit::FBuildResult& Out,const FString& Path)
{
    Out={};Out.Manifest=MakeShared<FJsonObject>();FString Text;TSharedPtr<FJsonObject> Input;
    const auto Fail=[&](FString Why){Out.Error=Why;Out.Manifest->SetStringField(TEXT("error"),Why);return false;};
    if(!M||!M->Hero||!M->Divinity||!M->Progression||M->Progression->IsPersistentProfile()||!FFileHelper::LoadFileToString(Text,*Path)||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Input)||!Input)return Fail(TEXT("Invalid detached reported-build fixture"));
    auto* P=M->Progression.Get();auto* D=M->Divinity.Get();M->Phase=ERoguePhase::Preparation;
    if(!P->SelectCharacter(FName(*Input->GetStringField(TEXT("character")))))return Fail(TEXT("Reported character selection rejected"));
    const int32 CharacterLevel=Input->GetIntegerField(TEXT("character_level"));
    if(CharacterLevel<1||CharacterLevel>50||!P->AwardRun(FGuid::NewGuid(),0,{},P->GetExperienceForCharacterLevel(CharacterLevel),P->GetActiveCharacterId()))
        return Fail(TEXT("Reported character-level fixture rejected"));
    P->Inventory.Reset();P->Equipped.Init(FGuid(),9);FRandomStream GearRandom(1744205634);
    // This is an exact named report fixture, not an arbitrary gear generator.
    // Reject a mistyped base rather than silently taking legacy fallback stats.
    const FName ReportedBases[]={TEXT("Earthsplitter"),TEXT("BronzeCuirass"),TEXT("StygianSandals"),TEXT("GorgonCharm"),
        TEXT("HuntersBelt"),TEXT("BronzeGauntlets"),TEXT("ObsidianBand"),TEXT("MoonstoneRing"),TEXT("CorinthianHelm")};
    TSet<int32> GearSlots;
    for(const auto& Value:Input->GetArrayField(TEXT("gear")))
    {
        const auto J=Value->AsObject();const int32 Slot=J->GetIntegerField(TEXT("slot"));
        const FName Base(*J->GetStringField(TEXT("base")));FRogueItem Item;
        const int32 ItemLevel=J->GetIntegerField(TEXT("level"));
        if(Slot<0||Slot>=UE_ARRAY_COUNT(ReportedBases)||GearSlots.Contains(Slot)||Base!=ReportedBases[Slot]||ItemLevel<1||ItemLevel>50)
            return Fail(TEXT("Invalid reported equipment slot, base or level"));
        GearSlots.Add(Slot);
        if(Slot==0)Item=P->GenerateNamedItem(GearRandom,J->GetIntegerField(TEXT("level")),Base);
        else
        {
            Item.Id=FGuid::NewGuid();Item.BaseId=Base;Item.Name=Base.ToString();Item.ItemLevel=J->GetIntegerField(TEXT("level"));Item.Rarity=ERogueRarity::Rare;
            Item.Slot=Slot==7?ERogueSlot::Ring:Slot==8?ERogueSlot::Head:static_cast<ERogueSlot>(Slot);
        }
        if(!Item.Id.IsValid())return Fail(TEXT("Reported named item could not be generated"));
        Item.Affixes.Reset();
        for(const auto& A:J->GetArrayField(TEXT("affixes")))
        {
            FRogueAffixRoll Roll;const FString Type=A->AsObject()->GetStringField(TEXT("type"));
            const int64 Ordinal=StaticEnum<ERogueAffix>()->GetValueByNameString(Type);
            if(Ordinal<0||Ordinal>int64(ERogueAffix::EarthDamage))return Fail(TEXT("Unknown reported affix ")+Type);
            Roll.Type=static_cast<ERogueAffix>(Ordinal);Roll.Value=A->AsObject()->GetNumberField(TEXT("value"));
            if(!FMath::IsFinite(Roll.Value)||Roll.Value<0.f)return Fail(TEXT("Invalid reported affix value"));
            Item.Affixes.Add(Roll);
        }
        P->Inventory.Add(Item);P->Equipped[Slot]=Item.Id;
    }
    P->TalentRanks.Init(0,P->GetTalents().Num());
    for(const auto& T:Input->GetArrayField(TEXT("talents")))
    {
        const FName Id(*T->AsObject()->GetStringField(TEXT("id")));const int32 Rank=T->AsObject()->GetIntegerField(TEXT("rank"));
        const int32 Index=P->GetTalents().IndexOfByPredicate([&](const auto& V){return V.Id==Id;});
        if(Index<0||Rank<0||Rank>P->GetTalents()[Index].MaxRank)return Fail(TEXT("Invalid reported talent ")+Id.ToString());
        P->TalentRanks[Index]=Rank;
    }
    M->RunCharacterId=P->GetActiveCharacterId();M->Level=Input->GetIntegerField(TEXT("run_level"));
    M->BoonRanks.Init(0,D->GetDefinitions().Num());M->BoonRarities.Init(ERogueRarity::Common,D->GetDefinitions().Num());
    D->Reset();M->Hero->ResetForRun();M->Phase=ERoguePhase::Playing;
    if(!RogueEvolutionMaxAudit::BankSpark(M,Out.Error))return Fail(Out.Error);
    M->Hero->ResetForRun(); // The real guard fight must not seed timed item/kill effects.
    TArray<TSharedPtr<FJsonValue>> Receipts,Masteries;
    const auto& Entries=Input->GetArrayField(TEXT("powers"));int32 Remaining=0;
    TSet<FName> PowerIds;
    for(const auto& E:Entries)
    {
        const auto J=E->AsObject();const FName Id(*J->GetStringField(TEXT("id")));
        const int32 Index=D->FindPower(Id),Rank=J->GetIntegerField(TEXT("rank"));
        const int64 Rarity=StaticEnum<ERogueRarity>()->GetValueByNameString(J->GetStringField(TEXT("rarity")));
        if(Index<0||PowerIds.Contains(Id)||Rank<1||Rank>1000||Rarity<0||Rarity>int64(ERogueRarity::Legendary)||
            (!D->GetDefinitions()[Index].bRepeatable&&Rank>D->GetDefinitions()[Index].MaxRank))return Fail(TEXT("Invalid reported power rank or rarity ")+Id.ToString());
        PowerIds.Add(Id);Remaining+=Rank;
    }
    while(Remaining>0)
    {
        bool Advanced=false;
        for(const auto& V:Entries)
        {
            const auto J=V->AsObject();const FName Id(*J->GetStringField(TEXT("id")));const int32 Index=D->FindPower(Id);
            if(Index<0)return Fail(TEXT("Unknown reported power ")+Id.ToString());
            if(D->GetRank(Id)>=J->GetIntegerField(TEXT("rank")))continue;
            if(!RogueEvolutionMaxAudit::EarnMastery(M,Id,Masteries,Out.Error))return Fail(Out.Error);
            const bool Acquire=D->GetCategory(Id)==ERoguePowerCategory::Power&&D->GetRank(Id)==0;
            const auto Source=Acquire?ERogueChoiceSource::PowerScroll:ERogueChoiceSource::LevelUp;
            const auto Quality=static_cast<ERogueRarity>(StaticEnum<ERogueRarity>()->GetValueByNameString(J->GetStringField(TEXT("rarity"))));
            if(!D->IsEligibleForChoice(Index,Source)||!D->HasMeaningfulUpgrade(Index,Quality))continue;
            D->GenerateChoices(Source);M->BoonChoices={Index};M->BoonChoiceRarities={Quality};M->Phase=ERoguePhase::ChoosingBoon;
            if(!D->AcquireChoice(0))return Fail(TEXT("Reported purchase rejected ")+Id.ToString());
            M->Phase=ERoguePhase::Playing;M->Hero->RefreshStats();--Remaining;Advanced=true;
            auto R=MakeShared<FJsonObject>();R->SetStringField(TEXT("id"),Id.ToString());R->SetNumberField(TEXT("rank"),D->GetRank(Id));
            R->SetStringField(TEXT("rarity"),J->GetStringField(TEXT("rarity")));Receipts.Add(RogueEvolutionMaxAudit::Json(R));
        }
        if(!Advanced)return Fail(TEXT("Reported build contains unreachable purchases"));
    }
    Out.OwnedSources.Add(Parent);
    for(const auto& V:Entries){const FName Id(*V->AsObject()->GetStringField(TEXT("id")));if(Id!=Parent)Out.SupportSources.Add(Id);}
    Out.Manifest->SetObjectField(TEXT("reported_fixture"),Input);Out.Manifest->SetArrayField(TEXT("purchase_order"),Receipts);
    Out.Manifest->SetArrayField(TEXT("mastery_fixtures"),Masteries);Out.Manifest->SetStringField(TEXT("budget"),TEXT("reported"));
    Out.Manifest->SetNumberField(TEXT("focal_cadence_investment"),D->GetPowerCadenceInvestment(Parent));
    Out.Manifest->SetNumberField(TEXT("focal_cadence_seconds"),D->GetPowerCadenceSeconds(Parent));
    Out.Manifest->SetNumberField(TEXT("focal_cadence_improvements"),double(D->GetPowerCadenceImprovementCount(Parent)));
    Out.Manifest->SetBoolField(TEXT("success"),true);Out.Success=true;return true;
}
}
#endif
