#include "RogueDamage.h"

float FRogueDamageTypeValues::Get(ERogueDamageType Type) const
{
    switch(Type)
    {
    case ERogueDamageType::Physical:return Physical;
    case ERogueDamageType::Magic:return Magic;
    case ERogueDamageType::Fire:return Fire;
    case ERogueDamageType::Lightning:return Lightning;
    case ERogueDamageType::Ice:return Ice;
    case ERogueDamageType::Earth:return Earth;
    default:return 0.f;
    }
}

ERogueDamageType RogueDamage::TypeForSource(FName SourceId,ERogueDamageType Fallback)
{
    FString Id=SourceId.ToString();
    Id.RemoveFromStart(TEXT("Power."));Id.RemoveFromStart(TEXT("Effect."));
    if(Id==TEXT("Thunderbolt")||Id==TEXT("Stormchain")||Id==TEXT("StaticField")||Id==TEXT("IonSparks")||
        Id==TEXT("OlympianTempest")||Id==TEXT("Pickup.OdynLightningBolt"))return ERogueDamageType::Lightning;
    if(Id==TEXT("FrostNova")||Id==TEXT("GlacialTrail")||Id==TEXT("EternalWinter")||Id==TEXT("FrozenSpikes")||
        Id==TEXT("MoonChill"))return ERogueDamageType::Ice;
    if(Id==TEXT("EmberFan")||Id==TEXT("CinderTrail")||Id==TEXT("SearingBrand")||Id==TEXT("EmberBurst"))return ERogueDamageType::Fire;
    if(Id==TEXT("StoneWard")||Id==TEXT("FaultLine")||Id==TEXT("GraniteRing"))return ERogueDamageType::Earth;
    if(Id==TEXT("BloodNova")||Id==TEXT("Rend")||Id==TEXT("WrathOfAres")||Id==TEXT("Thornlash")||Id==TEXT("BirdSwarm")||
        Id==TEXT("WildHunt"))return ERogueDamageType::Physical;
    return Fallback;
}

ERogueDamageType RogueDamage::TypeForSource(FName SourceId,bool bLegacyPhysical)
{
    return TypeForSource(SourceId,bLegacyPhysical?ERogueDamageType::Physical:ERogueDamageType::Magic);
}

ERogueDamageDelivery RogueDamage::DeliveryForSource(FName SourceId)
{
    const FString Id=SourceId.ToString();
    if(Id.StartsWith(TEXT("Weapon.")))return ERogueDamageDelivery::Weapon;
    if(Id.StartsWith(TEXT("Summon.")))return ERogueDamageDelivery::Summon;
    return ERogueDamageDelivery::None;
}

FRogueDamageHit RogueDamage::LegacyHit(float Amount,bool bPhysical,FName SourceId,bool bSummon)
{
    FRogueDamageHit Hit;Hit.Amount=Amount;Hit.Type=TypeForSource(SourceId,bPhysical);Hit.SourceId=SourceId;
    Hit.Delivery=DeliveryForSource(SourceId);Hit.bFromSummon=bSummon;
    if(bSummon)Hit.Delivery|=ERogueDamageDelivery::Summon;
    return Hit;
}

FString RogueDamage::TypeName(ERogueDamageType Type)
{
    switch(Type)
    {
    case ERogueDamageType::Physical:return TEXT("Physical");case ERogueDamageType::Fire:return TEXT("Fire");
    case ERogueDamageType::Lightning:return TEXT("Lightning");case ERogueDamageType::Ice:return TEXT("Ice");
    case ERogueDamageType::Earth:return TEXT("Earth");default:return TEXT("Magic");
    }
}

float RogueDamage::ResolveAmount(float Amount,float TypeBonus,float Resistance,float Vulnerability)
{
    if(!FMath::IsFinite(Amount)||Amount<=0.f)return 0.f;
    TypeBonus=FMath::IsFinite(TypeBonus)?TypeBonus:0.f;Resistance=FMath::IsFinite(Resistance)?Resistance:0.f;
    Vulnerability=FMath::IsFinite(Vulnerability)?Vulnerability:0.f;
    return Amount*FMath::Max(0.f,1.f+TypeBonus)*(1.f-FMath::Clamp(Resistance,-1.f,.95f))*(1.f+FMath::Clamp(Vulnerability,0.f,1.f));
}
