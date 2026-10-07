#include "RogueVFX.h"
#include "RogueLightingSubsystem.h"
#include "RogueRotation.h"
#include "RogueWorldProjection.h"
#include "RogueArtSpriteComponent.h"
#include "RogueAscensionArt.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueCombatArt.h"
#include "RogueAudio.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    FLinearColor LightColor(ERogueVFXSchool School)
    {
        static const FLinearColor Colors[]={ { .35f,.62f,1.f },{1.f,.18f,.045f},{.32f,.72f,1.f},
            {.08f,.55f,1.f},{1.f,.66f,.22f},{.25f,.8f,.3f},{.5f,.18f,.95f},{.5f,.9f,.65f},{.3f,.6f,.18f} };
        return Colors[FMath::Clamp(int32(School),0,8)];
    }
    TMap<TWeakObjectPtr<UWorld>,TWeakObjectPtr<ARogueVFXSystem>> WorldRenderers;
    float Heading(FVector Direction) { return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y,Direction.X)); }
    FLinearColor EffectTint(ERogueVFXSchool School,int32 Row,float Opacity)
    {
        // Pan's dark feathers and moss need contrast against the basalt floor.
        // Lift their authored colors in linear light, preserving user opacity.
        const float Brightness=School==ERogueVFXSchool::Pan?(Row==2?3.f:2.f):1.f;
        return FLinearColor(Brightness,Brightness,Brightness,Opacity);
    }
    FVector EffectOffset(ERogueVFXSchool School,int32 Row,ERogueVFXFacing Facing,float Height)
    {
        if(Facing==ERogueVFXFacing::Ground) return FVector(0,0,6);
        const bool bStanding=Facing==ERogueVFXFacing::Upright && (Row==2 ||
            ((Row==1 || Row==3) && (School==ERogueVFXSchool::Ares || School==ERogueVFXSchool::Poseidon)) ||
            (Row==3 && (School==ERogueVFXSchool::Hades||School==ERogueVFXSchool::Pan)));
        // Upright ground eruptions have their base at the effect origin. Centering
        // these large planes would put the lower half underneath opaque terrain.
        return bStanding?URogueArtSpriteComponent::FootOffset(Height)+FVector(0,0,4):FVector(0,0,34);
    }
}
ARogueVFXSystem::ARogueVFXSystem()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("VFXRoot"));
    SetCanBeDamaged(false);
}
ARogueVFXSystem* ARogueVFXSystem::Get(const UObject* Context,bool bCreate)
{
    UWorld* World=Context?Context->GetWorld():nullptr;
    if(!World) return nullptr;
    if(const auto* Existing=WorldRenderers.Find(World); Existing && Existing->IsValid()) return Existing->Get();
    if(!bCreate) return nullptr;
    ARogueVFXSystem* Result=World->SpawnActor<ARogueVFXSystem>();
    if(Result) WorldRenderers.Add(World,Result);
    return Result;
}
void ARogueVFXSystem::ResetWorld(const UObject* Context) { if(auto* V=Get(Context,false)) V->Reset(); }
UTexture2D* ARogueVFXSystem::SchoolTexture(ERogueVFXSchool School)
{
    static const TCHAR* Names[]={TEXT("Zeus"),TEXT("Ares"),TEXT("Demeter"),TEXT("Poseidon"),TEXT("Athena"),TEXT("Artemis"),TEXT("Hades"),TEXT("Hermes"),TEXT("Pan")};
    static TWeakObjectPtr<UTexture2D> Cache[9];
    const int32 Index=FMath::Clamp(int32(School),0,8);
    if(!Cache[Index].IsValid())
    {
        const FString Path=Index==8?TEXT("/Game/Art/Pan/T_VFXPan.T_VFXPan"):FString::Printf(TEXT("/Game/Art/Refinement/T_VFX%s.T_VFX%s"),Names[Index],Names[Index]);
        Cache[Index]=LoadObject<UTexture2D>(nullptr,*Path);
    }
    return Cache[Index].Get();
}
void ARogueVFXSystem::GetFrameRegion(ERogueVFXSchool School,int32 Row,int32 Frame,FVector2D& UV,FVector2D& UVSize)
{
    // Original whole RGBA sheets are 1774x887 (Athena1773x887). Read-only alpha
    // analysis selects 2px near dense crests and 6px in diffuse gutters; no raster edits.
    // Each row uses one symmetric margin throughout its cycle to avoid pivot/scale jitter.
    static const FVector2D Margins[9][4]={
        { {3,6},{6,6},{6,6},{6,6} }, // Zeus: preserve the long arrow tips.
        { {2,6},{6,6},{6,2},{6,2} }, // Ares: crescents and tall eruption/smoke.
        { {2,6},{2,6},{2,6},{6,2} }, // Demeter: broad ice crests and tall crystal spiral.
        { {2,6},{2,6},{2,6},{6,3} }, // Poseidon: preserve foam close to side boundaries.
        { {6,6},{6,6},{6,6},{6,6} }, // Athena: ample dense-core separation.
        { {6,6},{3,6},{6,6},{6,6} }, // Artemis: retain a broad burst's outer leaves.
        { {3,6},{6,6},{3,6},{6,2} }, // Hades: retain the tall departing soul.
        { {6,6},{6,6},{6,6},{6,6} }, // Hermes: bright feather cores remain inside all gutters.
        { {3,3},{3,3},{3,3},{3,3} }  // Pan: whole 1774x887 source, retain vine tips and bird wings.
    };
    const int32 S=FMath::Clamp(int32(School),0,8), R=FMath::Clamp(Row,0,3), F=FMath::Clamp(Frame,0,7);
    const FVector2D Dimensions(S==4?1773.:1774.,887.);
    const FVector2D Margin=Margins[S][R]/Dimensions;
    UV=FVector2D(F*.125,R*.25)+Margin;
    UVSize=FVector2D(.125,.25)-Margin*2.;
}

ERogueVFXFacing ARogueVFXSystem::GetRowFacing(ERogueVFXSchool School,int32 Row)
{
    using F=ERogueVFXFacing;
    // Inspected whole source sheets: ice patches, graves, hourglasses, flames,
    // shields and souls already contain their upright perspective. Laying them
    // on XY or rotating them with the cast direction turns the artwork sideways.
    static const F Facing[9][4]={
        {F::Travel,F::Upright,F::Ground,F::Ground},  // Zeus: electrical floor discs.
        {F::Travel,F::Upright,F::Ground,F::Upright}, // Ares: upright eruption/smoke.
        {F::Travel,F::Upright,F::Upright,F::Upright},// Demeter: standing ice crystals.
        {F::Upright,F::Upright,F::Ground,F::Upright},// Poseidon: side-view wave crests.
        {F::Travel,F::Upright,F::Ground,F::Upright}, // Athena: upright winged shields.
        {F::Travel,F::Upright,F::Ground,F::Upright}, // Artemis: upright lunar crests.
        {F::Travel,F::Upright,F::Upright,F::Upright},// Hades: graves and rising souls.
        {F::Travel,F::Upright,F::Upright,F::Upright},// Hermes: hourglass and wing plume.
        {F::Travel,F::Upright,F::Ground,F::Upright}  // Pan: outward vines, overhead flock, standing rocks.
    };
    return Facing[FMath::Clamp(int32(School),0,8)][FMath::Clamp(Row,0,3)];
}
FVector2D ARogueVFXSystem::ProjectDirection(FVector Direction)
{
    // Image +U is screen-right and +V is screen-down in the approved view.
    return RogueWorldProjection::ScreenDirection(Direction);
}
FQuat ARogueVFXSystem::GetFacingRotation(ERogueVFXFacing Facing,float AngleDegrees)
{
    if(Facing==ERogueVFXFacing::Ground) return FRotator(0,AngleDegrees,0).Quaternion();
    const FQuat Billboard=URogueArtSpriteComponent::BillboardRotation().Quaternion();
    if(Facing==ERogueVFXFacing::Upright) return Billboard;
    if(Facing==ERogueVFXFacing::Travel)
    {
        const float Radians=FMath::DegreesToRadians(AngleDegrees);
        const FVector2D Projected=ProjectDirection(FVector(FMath::Cos(Radians),FMath::Sin(Radians),0));
        AngleDegrees=FMath::RadiansToDegrees(FMath::Atan2(Projected.Y,Projected.X));
    }
    return Billboard*FQuat(FVector::UpVector,FMath::DegreesToRadians(AngleDegrees));
}

const TArray<FRoguePowerVFXMapping>& ARogueVFXSystem::PowerMappings()
{
    using S=ERogueVFXSchool; using V=ERogueVFXStyle;
    static const TArray<FRoguePowerVFXMapping> Map={
        {TEXT("Thunderbolt"),S::Zeus,V::Bolt,TEXT("Automatic strike"),TEXT("Descending lightning lance and compact electrical impact")},
        {TEXT("Stormchain"),S::Zeus,V::Arc,TEXT("Each chained thunderbolt"),TEXT("Directional fork joining actual successive targets")},
        {TEXT("StaticField"),S::Zeus,V::Field,TEXT("Four-second pulse"),TEXT("Low electrical lattice with orbiting arc fragments")},
        {TEXT("IonSparks"),S::Zeus,V::Arc,TEXT("Critical proc"),TEXT("Short thin arc from the critical target to its neighbor")},
        {TEXT("HighVoltage"),S::Zeus,V::Shards,TEXT("Thunderbolt amplification"),TEXT("Three short outward lightning branches at impact")},
        {TEXT("OlympianTempest"),S::Zeus,V::Bolt,TEXT("Each tempest target"),TEXT("Twin sky lances with staggered visual aftershock")},
        {TEXT("Rend"),S::Ares,V::Impact,TEXT("Primary bleeding hit"),TEXT("Directional crimson cut and restrained blood flecks")},
        {TEXT("BloodNova"),S::Ares,V::Wave,TEXT("Five-second pulse"),TEXT("Expanding radial blood blades with a low crimson plume")},
        {TEXT("ExecutionersDue"),S::Ares,V::Shards,TEXT("Primary hit below 35 percent health"),TEXT("Crossed crimson execution cuts")},
        {TEXT("CrimsonFeast"),S::Ares,V::Heal,TEXT("Bleeding kill healing"),TEXT("Blood motes rising into the hero")},
        {TEXT("WarCry"),S::Ares,V::Fan,TEXT("War cry activation"),TEXT("Three outward crimson shout wedges and a brief body flare")},
        {TEXT("WrathOfAres"),S::Ares,V::Shards,TEXT("Bleeding kill nova"),TEXT("Six radial blood cleaves and a ground impact")},
        {TEXT("FrostNova"),S::Demeter,V::Shards,TEXT("Nova pulse"),TEXT("Six outward ice shards with a fractured frost floor")},
        {TEXT("Winterbite"),S::Demeter,V::Impact,TEXT("Primary chill hit"),TEXT("Small faceted ice fracture")},
        {TEXT("GlacialTrail"),S::Demeter,V::Wake,TEXT("Dodge pulse"),TEXT("Upright frost crystals along the dodge and its full affected area")},
        {TEXT("DeepFreeze"),S::Demeter,V::Field,TEXT("Frost nova amplification"),TEXT("Crystalline outer shards at the upgraded radius")},
        {TEXT("RimeWard"),S::Demeter,V::Shield,TEXT("Ward becomes ready after its uninterrupted recharge"),TEXT("Brief upright ice plates around the hero")},
        {TEXT("EternalWinter"),S::Demeter,V::Field,TEXT("Legendary pulse"),TEXT("Broad fragmented frost field and drifting snow lances")},
        {TEXT("TidalWave"),S::Poseidon,V::Wave,TEXT("Targeted wave pulse"),TEXT("Layered forward water crests over the affected floor")},
        {TEXT("Undertow"),S::Poseidon,V::Vortex,TEXT("Outward knockback pulse"),TEXT("Expanding water spiral with outward spreading foam arms")},
        {TEXT("Seafoam"),S::Poseidon,V::Heal,TEXT("Healing tick"),TEXT("Rising blue foam and three soft water droplets")},
        {TEXT("Breakwater"),S::Poseidon,V::Shield,TEXT("Dodge guard"),TEXT("Two upright curved water shields following the hero")},
        {TEXT("Riptide"),S::Poseidon,V::Wake,TEXT("Every fifth volley"),TEXT("A forward narrow crest with a full-radius impact wash")},
        {TEXT("Deluge"),S::Poseidon,V::Field,TEXT("Legendary pulse"),TEXT("Wide crossing water crests with rolling foam fragments")},
        {TEXT("Aegis"),S::Athena,V::Shield,TEXT("Damage received"),TEXT("A short bronze-gold shield flash")},
        {TEXT("Retaliation"),S::Athena,V::Shards,TEXT("Damage retaliation pulse"),TEXT("Radial gold spear rays and a compact center flash")},
        {TEXT("SacredGround"),S::Athena,V::Field,TEXT("Holy ground pulse"),TEXT("Low golden sanctuary seal and four upright light motes")},
        {TEXT("Bulwark"),S::Athena,V::Shield,TEXT("Damage received below half health"),TEXT("Paired heavy shield plates")},
        {TEXT("DivineReprisal"),S::Athena,V::Fan,TEXT("Every fourth volley"),TEXT("Two authored gold lances matching the real secondary spears")},
        {TEXT("UnbrokenOath"),S::Athena,V::Heal,TEXT("Low-health rescue"),TEXT("Rising golden wings plus the actual rescue nova footprint")},
        {TEXT("HuntersMark"),S::Artemis,V::Shield,TEXT("Critical mark application"),TEXT("Small lunar target crest above the marked enemy")},
        {TEXT("Ricochet"),S::Artemis,V::Arc,TEXT("Completed primary chain jump"),TEXT("Short green arrow afterimage at the real turning point")},
        {TEXT("Farsight"),S::Artemis,V::Wake,TEXT("Primary release"),TEXT("Long thin emerald flight streak")},
        {TEXT("SilverVolley"),S::Artemis,V::Fan,TEXT("Primary release"),TEXT("Paired silver-green arrow trails at the bow")},
        {TEXT("PredatorsFocus"),S::Artemis,V::Impact,TEXT("Critical primary hit"),TEXT("Focused lunar star impact")},
        {TEXT("WildHunt"),S::Artemis,V::Fan,TEXT("Every third volley"),TEXT("Five green spectral arrowheads on actual hunting arrows")},
        {TEXT("AsphodelLegion"),S::Hades,V::Gate,TEXT("Warrior replenishment"),TEXT("Low cracked grave opening under each arriving warrior")},
        {TEXT("ShadesOfStyx"),S::Hades,V::Souls,TEXT("Ghost replenishment and strike"),TEXT("Ascending soul ribbon then a spectral curse flare")},
        {TEXT("OssuaryArchers"),S::Hades,V::Gate,TEXT("Archer replenishment and shot"),TEXT("Narrow grave slit and violet bone-arrow wake")},
        {TEXT("GraveCaptain"),S::Hades,V::Fan,TEXT("Captain replenishment and cleave"),TEXT("Three spectral crescent cuts following the real cleave cone")},
        {TEXT("GravePact"),S::Hades,V::Shield,TEXT("Acquisition or quality upgrade"),TEXT("Brief violet pact crest as live army stats improve")},
        {TEXT("SoulHarvest"),S::Hades,V::Souls,TEXT("Soul earned and burst ghost arrival"),TEXT("Soul wisps departing the defeated foe and rising at arrival")},
        {TEXT("UnfinishedBusiness"),S::Hades,V::Souls,TEXT("Acquisition and ally expiry"),TEXT("Small fading soul ribbon above the ally")},
        {TEXT("FuneralRites"),S::Hades,V::Wave,TEXT("Summon kill nova"),TEXT("Low grave eruption with six outward soul shards")},
        {TEXT("ArmyOfForgotten"),S::Hades,V::Gate,TEXT("Legendary warrior arrivals"),TEXT("Broad split grave gate and staggered ash plumes")},
        {TEXT("ProcessionOfStyx"),S::Hades,V::Souls,TEXT("Legendary ghost arrivals"),TEXT("Three rising spectral ribbons around each ghost")},
        {TEXT("FleetFoot"),S::Hermes,V::Wake,TEXT("Hero movement"),TEXT("Subtle wind strokes behind moving feet")},
        {TEXT("QuickHands"),S::Hermes,V::Fan,TEXT("Every fourth primary release"),TEXT("Two compact hand-speed afterimages")},
        {TEXT("Slipstream"),S::Hermes,V::Wake,TEXT("Dodge speed boost"),TEXT("Long wind wake and a brief follow-on body swirl")},
        {TEXT("SecondWind"),S::Hermes,V::Heal,TEXT("Dodge healing"),TEXT("Three upward pale-green breaths")},
        {TEXT("MessengerWings"),S::Hermes,V::Shield,TEXT("Acquisition or quality upgrade"),TEXT("Small winged crest around the hero's feet")},
        {TEXT("StolenTime"),S::Hermes,V::Time,TEXT("Legendary slow pulse"),TEXT("Upright hourglass and animated wing wisps across the true slow radius")},
        {TEXT("TitansReach"),S::Ares,V::Fan,TEXT("Range acquisition or upgrade"),TEXT("Short expanding crimson reach accents; primary geometry carries the ongoing size")},
        {TEXT("AlphaPack"),S::Pan,V::Impact,TEXT("Wolf arrival and bite"),TEXT("Compact leaf burst around animated quadruped wolves; larger golden Alpha leads")},
        {TEXT("Thornlash"),S::Pan,V::Fan,TEXT("Four-second independent targeting"),TEXT("Growing vines connect the hero to separate enemies, with actor-following branch links")},
        {TEXT("BirdSwarm"),S::Pan,V::Field,TEXT("Persistent one-second damage ticks"),TEXT("Looping overhead birds enclose the actual rank-scaled damage radius")},
        {TEXT("StoneWard"),S::Pan,V::Shield,TEXT("Independent orbiting stone contact"),TEXT("Intact mossy boulders orbit clockwise and strike on each new physical contact")},
        {TEXT("WildGrowth"),S::Pan,V::Impact,TEXT("Nature range upgrade"),TEXT("Brief expanding leaf crest; live nature fields resize")},
        {TEXT("PackBond"),S::Pan,V::Impact,TEXT("Army support acquisition"),TEXT("Small golden-green bond burst as mixed army statistics update")},
        {TEXT("LivingStone"),S::Pan,V::Shield,TEXT("Stone support acquisition"),TEXT("Intact mossy stones orbit faster")},
        {TEXT("WildConcord"),S::Pan,V::Field,TEXT("Legendary nature amplification"),TEXT("Wide leaf-and-bird flourish; owned pack and stone fields gain a member")},
        {TEXT("EmberFan"),S::Ares,V::Fan,TEXT("Close cone"),TEXT("Outward ember wedges across the attack cone")},
        {TEXT("CinderTrail"),S::Ares,V::Field,TEXT("Burning ground"),TEXT("Low smoldering ground patch")},
        {TEXT("FaultLine"),S::Pan,V::Wake,TEXT("Advancing fissure"),TEXT("Successive jagged stone eruptions")},
        {TEXT("GraniteRing"),S::Pan,V::Wave,TEXT("Expanding shockwave"),TEXT("Outward stone fragments following the damaging wave")},
        {TEXT("MoonScythe"),S::Artemis,V::Fan,TEXT("Crescent sweep"),TEXT("Silver-green close-range crescent")},
        {TEXT("PestilentBloom"),S::Hades,V::Field,TEXT("Decaying ground"),TEXT("Violet ground bloom with spectral decay wisps")},
        {TEXT("FrozenSpikes"),S::Demeter,V::Shards,TEXT("Delayed eruption"),TEXT("Upright ice splinters over the marked floor")},
        {TEXT("SearingBrand"),S::Ares,V::Impact,TEXT("Branded target"),TEXT("Concentrated burning rune and embers")},
        {TEXT("Staff.Resonance"),S::Hades,V::Wave,TEXT("Staff impact burst"),TEXT("Compact purple impact shockwave")}
    };
    return Map;
}
const FRoguePowerVFXMapping* ARogueVFXSystem::FindPower(FName Id)
{ return PowerMappings().FindByPredicate([Id](const FRoguePowerVFXMapping& P){return P.PowerId==Id;}); }
ERogueVFXSchool ARogueVFXSystem::SchoolForPower(FName Id)
{
    if(const auto* P=FindPower(Id)) return P->School;
    if(Id==TEXT("StyxBleed")||Id==TEXT("EmberBurst")||Id==TEXT("CrimsonTide")) return ERogueVFXSchool::Ares;
    if(Id==TEXT("MoonChill")) return ERogueVFXSchool::Demeter;
    if(Id==TEXT("DawnNova")||Id==TEXT("Phalanx")) return ERogueVFXSchool::Athena;
    if(Id==TEXT("ArtemisVolley")||Id==TEXT("Windborne")||Id==TEXT("Bow")) return ERogueVFXSchool::Artemis;
    if(Id==TEXT("Roll")||Id==TEXT("SwiftStep")) return ERogueVFXSchool::Hermes;
    if(Id==TEXT("Spear")||Id==TEXT("Stone")) return ERogueVFXSchool::Athena;
    return ERogueVFXSchool::Hades;
}
bool ARogueVFXSystem::Visible(FVector Position,FVector2D Size) const
{
    const ARogueGameMode* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(!Mode||!IsValid(Mode->Hero)) return true;
    const float Margin=FMath::Clamp(float(Size.GetMax())*.6f,60.f,1300.f);
    return Mode->Hero->IsPointInCombatView(Position,-Margin);
}
int32 ARogueVFXSystem::Emit(ERogueVFXSchool School,int32 Row,FVector Position,FVector2D Size,float Duration,
    bool bWorldHeading,float Rotation,float StartScale,float EndScale,float Spin,FVector Velocity,float Delay,AActor* Follow,float Opacity,bool bLoop,int32 CustomCell,UMaterialInterface* MaterialParent)
{
    const float Strength=FMath::Clamp(ARogueHero::EffectsStrength(this),0.f,1.f);
    if(Strength<=0.f) { ++Counters.DisabledDrops; return INDEX_NONE; }
    if(!Visible(Position,Size)) { ++Counters.Culled; return INDEX_NONE; }
    int32 Index=Effects.IndexOfByPredicate([](const FEffect& E){return !E.bActive;});
    if(Index==INDEX_NONE)
    {
        if(Effects.Num()>=MaximumSprites) { ++Counters.CapacityDrops; return INDEX_NONE; }
        auto* Sprite=NewObject<URogueArtSpriteComponent>(this);
        Sprite->SetupAttachment(RootComponent); AddInstanceComponent(Sprite); Sprite->RegisterComponent();
        Sprite->SetComponentTickEnabled(false); Sprite->TranslucencySortPriority=1;
        Index=Effects.AddDefaulted(); Sprites.Add(Sprite);
    }
    UTexture2D* Texture=CustomCell>=0?RogueCombatArt::Texture(CustomCell):SchoolTexture(School);
    if(!Texture && CustomCell>=0) {CustomCell=INDEX_NONE; Texture=SchoolTexture(School);}
    if(Texture) Textures.AddUnique(Texture);
    FEffect& E=Effects[Index]; E=FEffect(); E.bActive=true; E.bLoop=bLoop;
    E.CustomCell=CustomCell;
    E.School=School; E.Row=FMath::Clamp(Row,0,3); E.Origin=Position; E.Size=Size; E.Duration=FMath::Max(.08f,Duration); E.Delay=FMath::Max(0.f,Delay);
    E.Facing=GetRowFacing(School,E.Row);
    if(CustomCell>=0) E.Facing=(CustomCell==1||CustomCell==4)?ERogueVFXFacing::Ground:ERogueVFXFacing::Upright;
    // Sky lances and links supply an explicit screen-space direction.
    if(E.Facing==ERogueVFXFacing::Travel && !bWorldHeading) E.Facing=ERogueVFXFacing::ScreenDirection;
    E.bGround=E.Facing==ERogueVFXFacing::Ground;
    E.Rotation=E.Facing==ERogueVFXFacing::Upright?0.f:Rotation;
    // Spin is a magnitude at this boundary: future emitters inherit the same
    // counterclockwise convention, while upright artwork stays upright.
    E.Spin=E.Facing==ERogueVFXFacing::Upright?0.f:RogueRotation::CounterClockwise(Spin);
    E.StartScale=StartScale; E.EndScale=EndScale; E.Velocity=Velocity; E.Opacity=Opacity;
    E.Follow=Follow; if(IsValid(Follow)) E.FollowOffset=Position-Follow->GetActorLocation();
    URogueArtSpriteComponent* Sprite=Sprites[Index];
    Sprite->SetMaterialParent(MaterialParent);
    Sprite->TranslucencySortPriority=1;
    FVector2D UV,UVSize; GetFrameRegion(School,E.Row,0,UV,UVSize);
    if(CustomCell>=0) RogueCombatArt::Region(CustomCell,UV,UVSize);
    const FVector2D RegionScale=CustomCell>=0?FVector2D(1,1):UVSize*FVector2D(8,4);
    Sprite->SetArt(Texture,UV,UVSize,Size.X*StartScale*RegionScale.X,Size.Y*StartScale*RegionScale.Y,EffectTint(School,E.Row,Opacity*Strength));
    Sprite->SetWorldLocation(Position+EffectOffset(School,E.Row,E.Facing,Size.Y*StartScale*RegionScale.Y));
    Sprite->SetWorldRotation(GetFacingRotation(E.Facing,E.Rotation));
    Sprite->SetVisibility(Texture && Delay<=0.f);
    ++Counters.Accepted;
    Counters.PeakActive=FMath::Max(Counters.PeakActive,GetSnapshot().ActiveCount);
    return Index;
}
void ARogueVFXSystem::Release(int32 Index)
{ Effects[Index].bActive=false; Effects[Index].Follow.Reset(); Effects[Index].VineTarget.Reset(); Sprites[Index]->SetVisibility(false); }
void ARogueVFXSystem::Tick(float Dt)
{
    Super::Tick(Dt);
    const float Strength=FMath::Clamp(ARogueHero::EffectsStrength(this),0.f,1.f);
    if(Strength<=0.f) { Reset(); return; }
    const auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<ARogueGameMode>():nullptr;
    if(Mode && (Mode->Phase==ERoguePhase::Preparation || Mode->Phase==ERoguePhase::Victory || Mode->Phase==ERoguePhase::Defeat)) { Reset(); return; }
    if(Mode && Mode->Phase!=ERoguePhase::Playing) return;
    if(!MoltenRiverNodes.IsEmpty())
    {MoltenVisualAge+=FMath::Max(0.f,Dt);UpdateMoltenRiver(Strength);}
    for(int32 I=0;I<Effects.Num();++I)
    {
        FEffect& E=Effects[I]; if(!E.bActive) continue;
        E.Age+=FMath::Max(0.f,Dt); const float Time=E.Age-E.Delay;
        if(Time<0.f) continue;
        if(Time>=E.Duration&&E.PersistentId.IsNone()) { Release(I); continue; }
        if(E.bThornVine) { UpdateThornVine(I,Strength); continue; }
        FVector Position=(E.Follow.IsValid()?E.Follow->GetActorLocation()+E.FollowOffset:E.Origin)+E.Velocity*Time;
        if(!Visible(Position,E.Size)) { ++Counters.Culled; Release(I); continue; }
        if(E.MasteryCell>=0) { UpdateMastery(I,Strength); continue; }
        if(E.AscensionForm>=0) { UpdateAscension(I,Strength); continue; }
        if(E.bPowerThread||E.bPowerContour) { UpdatePowerGeometry(I,Strength); continue; }
        const float T=E.PersistentId.IsNone()?Time/E.Duration:0.f;
        const bool bEarth=E.VisualId==TEXT("Earthsplitter");
        const int32 Frame=E.FixedFrame>=0?E.FixedFrame:(bEarth||E.CustomCell>=4)?FMath::Clamp(FMath::FloorToInt(T*4.f),0,3):E.CustomCell>=0?0:E.bLoop?FMath::FloorToInt(Time*8.f)%8:FMath::Clamp(FMath::FloorToInt(T*8.f),0,7);
        URogueArtSpriteComponent* Sprite=Sprites[I];
        FVector2D UV,UVSize; GetFrameRegion(E.School,E.Row,Frame,UV,UVSize);
        if(E.CustomCell>=0) RogueCombatArt::Region(E.CustomCell+(E.CustomCell>=4?Frame:0),UV,UVSize);
        if(bEarth&&EarthsplitterTexture())GetEarthsplitterFrameRegion(Frame,UV,UVSize);
        if(Frame!=E.Frame) { E.Frame=Frame; Sprite->SetUV(UV,UVSize); ++Counters.FrameChanges; }
        const float Scale=FMath::Lerp(E.StartScale,E.EndScale,T);
        const FVector2D RegionScale=bEarth&&EarthsplitterTexture()?GetEarthsplitterFrameScale(Frame):
            E.CustomCell>=0||bEarth?FVector2D(1,1):UVSize*FVector2D(8,4);
        // Tight frame rectangles grow from the committed ground origin, not
        // around their changing centers, preserving both pixel aspect and reach.
        if(bEarth)Position-=GetFacingRotation(E.Facing,E.Rotation).GetAxisX()*(E.Size.X*(1.f-RegionScale.X)*.5f);
        Sprite->SetWorldScale3D(FVector(E.Size.X*Scale*RegionScale.X/100.f,E.Size.Y*Scale*RegionScale.Y/100.f,1));
        Sprite->SetWorldLocation(Position+EffectOffset(E.School,E.Row,E.Facing,E.Size.Y*Scale*RegionScale.Y));
        const float Angle=E.Rotation+E.Spin*Time;
        Sprite->SetWorldRotation(GetFacingRotation(E.Facing,Angle));
        const float Fade=FMath::Min(1.f,(1.f-T)*4.f);
        Sprite->SetTint(EffectTint(E.School,E.Row,E.Opacity*Strength*Fade)*E.TintMultiplier);
        Sprite->SetVisibility(Sprite->GetArtTexture()!=nullptr);
    }
}
void ARogueVFXSystem::Reset()
{
    for(int32 I=0;I<Effects.Num();++I)if(Effects[I].bActive)Release(I);
    MoltenRiverNodes.Reset();MoltenVisualAge=0.f;MoltenLogicalOffset=FVector::ZeroVector;
    if(MoltenRiver)MoltenRiver->SetVisibility(false);
}
void ARogueVFXSystem::ApplyWorldOffset(const FVector& Offset,bool bWorldShift)
{
    Super::ApplyWorldOffset(Offset,bWorldShift);
    for(FEffect& E:Effects)if(E.bActive){E.Origin+=Offset;E.VineStart+=Offset;E.VineEnd+=Offset;E.VineVisibleStart+=Offset;E.VineVisibleEnd+=Offset;}
    for(auto& Node:MoltenRiverNodes){Node.From+=Offset;Node.To+=Offset;}
    MoltenCenter+=Offset;MoltenLogicalOffset-=Offset;
    if(!MoltenRiverNodes.IsEmpty())UpdateMoltenRiver(ARogueHero::EffectsStrength(this));
}
void ARogueVFXSystem::EndPlay(const EEndPlayReason::Type Reason)
{ Reset(); WorldRenderers.Remove(GetWorld()); Super::EndPlay(Reason); }
FRogueVFXSnapshot ARogueVFXSystem::GetSnapshot() const
{ FRogueVFXSnapshot S=Counters; S.PoolCount=Sprites.Num(); S.ActiveCount=0; for(const auto& E:Effects) S.ActiveCount+=E.bActive?1:0; return S; }
bool ARogueVFXSystem::HasAllSchoolArt() const
{ for(int I=0;I<9;++I) if(!SchoolTexture(static_cast<ERogueVFXSchool>(I))) return false; return true; }
TArray<FVector> ARogueVFXSystem::GetActivePositions() const
{ TArray<FVector> Positions; for(int I=0;I<Effects.Num();++I) if(Effects[I].bActive) Positions.Add(Sprites[I]->GetComponentLocation()); return Positions; }
TArray<FRogueVFXSpriteSnapshot> ARogueVFXSystem::GetActiveSprites() const
{
    TArray<FRogueVFXSpriteSnapshot> Result;
    for(int32 I=0;I<Effects.Num();++I)
    {
        const FEffect& E=Effects[I]; if(!E.bActive) continue;
        FRogueVFXSpriteSnapshot& S=Result.AddDefaulted_GetRef();
        S.School=E.School; S.Facing=E.Facing; S.Row=E.Row; S.Frame=FMath::Max(0,E.Frame); S.Age=E.Age;
        S.Position=Sprites[I]->GetComponentLocation(); S.Rotation=Sprites[I]->GetComponentQuat();
        S.PersistentId=E.PersistentId;
        S.VisualId=E.VisualId;
        S.SegmentStart=E.VineVisibleStart;S.SegmentEnd=E.VineVisibleEnd;
        const FVector Scale=Sprites[I]->GetComponentScale(); S.Size=FVector2D(Scale.X*100.,Scale.Y*100.);
    }
    return Result;
}
void ARogueVFXSystem::Impact(const UObject* Context,ERogueVFXSchool School,FVector Position,float Diameter)
{
    if(auto* V=Get(Context)) V->Emit(School,1,Position,FVector2D(Diameter,Diameter),.26f,false,0,.8f,1.05f);
    if(Diameter>=110.f)URogueLightingSubsystem::Pulse(Context,Position,LightColor(School),Diameter*1.1f,.46f,.28f);
}
void ARogueVFXSystem::ThornVine(const UObject* Context,FVector Start,FVector End,float Width,float Duration)
{
    const FVector Delta=End-Start;
    if(Delta.SizeSquared2D()<1.f) return;
    if(auto* V=Get(Context))
    {
        const int32 Index=V->Emit(ERogueVFXSchool::Pan,0,(Start+End)*.5f,FVector2D(Delta.Size2D(),Width),Duration,true,Heading(Delta),1,1);
        if(Index!=INDEX_NONE)
        {auto& E=V->Effects[Index];E.bThornVine=true;E.VisualId=TEXT("Thornlash");E.VineStart=Start;E.VineEnd=End;E.VineLifetime=Duration;V->UpdateThornVine(Index,ARogueHero::EffectsStrength(Context));}
    }
}
void ARogueVFXSystem::GetThornVineFrameRegion(int32 Frame,FVector2D& UV,FVector2D& UVSize)
{
    // Dense alpha bounds measured on the unchanged 1774x887 Pan source. The
    // mature connected vine ends at its target; loose final debris is omitted.
    static const int32 X[5][2]={{42,137},{244,405},{456,653},{674,880},{899,1099}};
    const int32 F=FMath::Clamp(Frame,0,4);UV=FVector2D(X[F][0]/1774.,54./887.);
    UVSize=FVector2D((X[F][1]-X[F][0])/1774.,130./887.);
}
void ARogueVFXSystem::GetThornVineAnchors(int32 Frame,FVector2D& Start,FVector2D& End)
{
    // Root and tip are real dense-alpha points at each cropped frame boundary.
    static const float RootY[5]={153,152,130,153,155},TipY[5]={106,146,125,136,135};
    const int32 F=FMath::Clamp(Frame,0,4);Start=FVector2D(0,(RootY[F]-54)/130.);End=FVector2D(1,(TipY[F]-54)/130.);
}
void ARogueVFXSystem::SetThornVine(const UObject* Context,FName Key,AActor* Source,AActor* Target,float Width,float Progress,float Age,bool bVisible,float Lifetime)
{
    if(Key.IsNone())return;
    auto* V=Get(Context,bVisible);if(!V)return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    if(!bVisible||!IsValid(Source)||!IsValid(Target)||Source->IsActorBeingDestroyed()||Target->IsActorBeingDestroyed()||ARogueHero::EffectsStrength(Context)<=0.f)
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    const FVector Start=Source->GetActorLocation(),End=Target->GetActorLocation();
    if(Index!=INDEX_NONE&&(!V->Effects[Index].bThornVine||V->Effects[Index].AscensionForm!=INDEX_NONE))
    {V->Release(Index);Index=INDEX_NONE;}
    if(Index==INDEX_NONE)
    {
        Index=V->Emit(ERogueVFXSchool::Pan,0,(Start+End)*.5f,FVector2D(FVector::Dist2D(Start,End),Width),100000.f,true,0,1,1);
        if(Index==INDEX_NONE)return;
    }
    auto& E=V->Effects[Index];E.bThornVine=true;E.bWorldVine=false;E.AscensionForm=E.MasteryCell=E.CustomCell=INDEX_NONE;E.PersistentId=Key;E.VisualId=TEXT("Thornlash");
    E.Follow=Source;E.FollowOffset=FVector::ZeroVector;E.VineTarget=Target;E.VineStart=Start;E.VineEnd=End;
    E.VineProgress=FMath::Clamp(Progress,0.f,1.f);E.VineAge=Age;E.VineLifetime=Lifetime;E.Size.Y=Width;E.Age=Age;
    V->UpdateThornVine(Index,ARogueHero::EffectsStrength(Context));
}
void ARogueVFXSystem::SetThornVineWorld(const UObject* Context,FName Key,FVector Start,FVector End,float Width,float Progress,float Age,bool bVisible,float Lifetime)
{
    if(Key.IsNone())return;
    auto* V=Get(Context,bVisible);if(!V)return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    if(!bVisible||ARogueHero::EffectsStrength(Context)<=0.f)
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    if(Index!=INDEX_NONE&&(!V->Effects[Index].bThornVine||V->Effects[Index].AscensionForm!=INDEX_NONE))
    {V->Release(Index);Index=INDEX_NONE;}
    if(Index==INDEX_NONE)
    {
        Index=V->Emit(ERogueVFXSchool::Pan,0,(Start+End)*.5f,FVector2D(FVector::Dist2D(Start,End),Width),100000.f,true,0,1,1);
        if(Index==INDEX_NONE)return;
    }
    auto& E=V->Effects[Index];E.bThornVine=E.bWorldVine=true;E.AscensionForm=E.MasteryCell=E.CustomCell=INDEX_NONE;E.PersistentId=Key;E.VisualId=TEXT("Thornlash");
    E.Follow.Reset();E.VineTarget.Reset();E.VineStart=Start;E.VineEnd=End;
    E.VineProgress=FMath::Clamp(Progress,0.f,1.f);E.VineAge=Age;E.VineLifetime=Lifetime;E.Size.Y=Width;E.Age=Age;
    V->UpdateThornVine(Index,ARogueHero::EffectsStrength(Context));
}
void ARogueVFXSystem::UpdateThornVine(int32 Index,float Strength)
{
    FEffect& E=Effects[Index];
    if(!E.bWorldVine&&!E.PersistentId.IsNone()&&(!E.Follow.IsValid()||!E.VineTarget.IsValid()||E.Follow->IsActorBeingDestroyed()||E.VineTarget->IsActorBeingDestroyed()))
    {Release(Index);return;}
    const FVector Start=E.Follow.IsValid()?E.Follow->GetActorLocation():E.VineStart;
    const FVector Target=E.VineTarget.IsValid()?E.VineTarget->GetActorLocation():E.VineEnd;
    const float Progress=E.PersistentId.IsNone()?FMath::Clamp(E.Age/.25f,0.f,1.f):E.VineProgress;
    const FVector End=FMath::Lerp(Start,Target,Progress);const FVector2D Projected=ProjectDirection(End-Start);
    const float Length=Projected.Size(),Width=FMath::Min(E.Size.Y,Length*.5f);
    URogueArtSpriteComponent* Sprite=Sprites[Index];E.VineVisibleStart=Start;E.VineVisibleEnd=End;
    if(Length<.1f){Sprite->SetVisibility(false);return;}
    const FVector Middle=(Start+End)*.5f;
    if(!Visible(Middle,FVector2D(Length,Width))){++Counters.Culled;Release(Index);return;}
    const int32 Frame=FMath::Min(4,FMath::FloorToInt(Progress*4.f));FVector2D UV,UVSize;GetThornVineFrameRegion(Frame,UV,UVSize);
    if(Frame!=E.Frame){E.Frame=Frame;++Counters.FrameChanges;}Sprite->SetUV(UV,UVSize);
    FVector2D Root,Tip;GetThornVineAnchors(Frame,Root,Tip);
    const float VerticalSpan=(Tip.Y-Root.Y)*Width;
    const float HorizontalSpan=FMath::Sqrt(FMath::Max(.001f,Length*Length-VerticalSpan*VerticalSpan));
    E.Size.X=HorizontalSpan;E.Facing=ERogueVFXFacing::ScreenDirection;
    E.Rotation=FMath::RadiansToDegrees(FMath::Atan2(Projected.Y,Projected.X)-FMath::Atan2(VerticalSpan,HorizontalSpan));
    const FQuat Rotation=GetFacingRotation(E.Facing,E.Rotation);
    // Align the actual measured root and tip, not a padded cell or its center.
    FVector Position=Start+Rotation.GetAxisX()*(HorizontalSpan*.5f)-Rotation.GetAxisY()*((Root.Y-.5f)*Width);
    const float LowestCorner=Position.Z-FMath::Abs(Rotation.GetAxisX().Z)*HorizontalSpan*.5f-FMath::Abs(Rotation.GetAxisY().Z)*Width*.5f;
    const float Clearance=FMath::Max(0.f,FMath::Max(Start.Z,End.Z)+6.f-LowestCorner);
    Position+=RogueWorldProjection::TowardCamera()*(Clearance/RogueWorldProjection::TowardCamera().Z);
    // View-axis clearance changes depth only: downward and upward vines retain
    // exactly the same screen endpoints and cannot disappear under the floor.
    Sprite->SetWorldLocation(Position);Sprite->SetWorldRotation(Rotation);Sprite->SetWorldScale3D(FVector(HorizontalSpan/100.f,Width/100.f,1));
    const float Age=E.PersistentId.IsNone()?E.Age:E.VineAge;
    const float Fade=FMath::Clamp((E.VineLifetime-Age)/.12f,0.f,1.f);
    Sprite->SetTint(EffectTint(E.School,E.Row,E.Opacity*Strength*Fade));Sprite->SetVisibility(Sprite->GetArtTexture()!=nullptr);
}
void ARogueVFXSystem::StoneShatter(const UObject* Context,FVector Position,float Diameter)
{
    auto* V=Get(Context);if(!V)return;
    int32 Fragments=0;
    for(const auto& Other:V->Effects)if(Other.bActive&&Other.VisualId==TEXT("StoneWard.Contact"))
    {
        ++Fragments;
        // Adjacent physical contacts share one small breaking-stone accent;
        // the real orbit contacts have already delivered their earned damage.
        if(Other.Origin.Equals(Position,38.f)){++V->Counters.Culled;return;}
    }
    if(Fragments>=12){++V->Counters.Culled;return;}
    const float DisplayDiameter=FMath::Clamp(Diameter*.22f,30.f,48.f);
    const int32 Index=V->Emit(ERogueVFXSchool::Pan,3,Position,FVector2D(DisplayDiameter),.32f,false,0,.8f,1.f,0,FVector::ZeroVector,0,nullptr,.68f);
    if(Index!=INDEX_NONE)V->Effects[Index].VisualId=TEXT("StoneWard.Contact");
}
void ARogueVFXSystem::SetPanPersistent(const UObject* Context,FName Key,int32 Row,FVector Position,FVector2D Size,bool bVisible,int32 FixedFrame,float Opacity)
{
    if(Key.IsNone()) return;
    auto* V=Get(Context,bVisible);if(!V) return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    if(!bVisible||ARogueHero::EffectsStrength(Context)<=0.f||!V->Visible(Position,Size))
    { if(Index!=INDEX_NONE) V->Release(Index);return; }
    if(Index==INDEX_NONE)
    {
        Index=V->Emit(ERogueVFXSchool::Pan,Row,Position,Size,100000.f,true,0,1,1,0,FVector::ZeroVector,0,nullptr,Row==2?.72f:.95f,true);
        if(Index==INDEX_NONE) return;
    }
    FEffect& E=V->Effects[Index];E.PersistentId=Key;E.Origin=Position;E.Size=Size;E.FixedFrame=FixedFrame;E.Opacity=Opacity;
    if(const auto* Mode=V->GetWorld()->GetAuthGameMode<ARogueGameMode>();Mode&&IsValid(Mode->Hero))
    { E.Follow=Mode->Hero.Get();E.FollowOffset=Position-Mode->Hero->GetActorLocation(); }
}
void ARogueVFXSystem::SetPowerPersistent(const UObject* Context,FName Key,FName PowerId,FVector Position,FVector2D Size,FVector Direction,bool bVisible,int32 Row,float Opacity)
{
    if(Key.IsNone())return;
    auto* V=Get(Context,bVisible);if(!V)return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    if(!bVisible||ARogueHero::EffectsStrength(Context)<=0.f||!V->Visible(Position,Size))
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    const auto School=SchoolForPower(PowerId);
    if(Row==1&&(PowerId==TEXT("Thunderbolt")||PowerId==TEXT("IonSparks")))
    {
        int32 Endpoints=0;bool Duplicate=false;
        for(int32 I=0;I<V->Effects.Num();++I)
        {
            const auto& Other=V->Effects[I];if(I==Index||!Other.bActive||Other.VisualId!=PowerId||Other.Row!=1||Other.bPowerThread||Other.bPowerContour)continue;
            ++Endpoints;Duplicate|=Other.Origin.Equals(Position,28.f);
        }
        if(Duplicate||(Index==INDEX_NONE&&Endpoints>=24)){if(Index!=INDEX_NONE)V->Release(Index);++V->Counters.Culled;return;}
    }
    // A stage may reuse its key for a new renderer. Reacquire the pooled sprite
    // so the prior atlas, material and renderer flags cannot survive the switch.
    if(Index!=INDEX_NONE)
    {
        const auto& Previous=V->Effects[Index];
        if(Previous.AscensionForm!=INDEX_NONE||Previous.bThornVine||Previous.bPowerThread||Previous.bPowerContour||Previous.MasteryCell!=INDEX_NONE||Previous.CustomCell!=INDEX_NONE||Previous.School!=School||Previous.Row!=Row)
        {V->Release(Index);Index=INDEX_NONE;}
    }
    if(Index==INDEX_NONE)
    {
        Index=V->Emit(School,Row,Position,Size,100000.f,true,Heading(Direction),1.f,1.f,0.f,FVector::ZeroVector,0.f,nullptr,Opacity,true);
        if(Index==INDEX_NONE)return;
    }
    auto& E=V->Effects[Index];E.PersistentId=Key;E.VisualId=PowerId;E.Origin=Position;E.Size=Size;E.AscensionForm=INDEX_NONE;E.bThornVine=E.bWorldVine=false;E.VineTarget.Reset();
    E.Follow.Reset();E.Rotation=Heading(Direction);E.Opacity=Opacity;
}
void ARogueVFXSystem::SetAscensionPersistent(const UObject* Context,FName Key,RogueAscensionArt::EForm Form,FVector Position,FVector2D Size,FVector Direction,bool bActive,float NormalizedAge,float Opacity)
{
    if(Key.IsNone())return;
    auto* V=Get(Context,bActive);if(!V)return;
    int32 Index=V->Effects.IndexOfByPredicate([Key](const FEffect& E){return E.bActive&&E.PersistentId==Key;});
    const float Strength=ARogueHero::EffectsStrength(Context);
    if(!bActive||Strength<=0.f||!V->Visible(Position,Size))
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    // Missing presentation must never prevent the caller's gameplay action.
    if(!RogueAscensionArt::Texture(Form)||!RogueAscensionArt::Material(Form))
    {if(Index!=INDEX_NONE)V->Release(Index);return;}
    if(Index!=INDEX_NONE&&V->Effects[Index].AscensionForm!=int32(Form))
    {V->Release(Index);Index=INDEX_NONE;}
    if(Index==INDEX_NONE)
    {
        Index=V->Emit(ERogueVFXSchool::Hades,0,Position,Size,100000.f,false,0,1,1,0,FVector::ZeroVector,0,nullptr,FMath::Clamp(Opacity,0.f,1.f),true,INDEX_NONE,RogueAscensionArt::Material(Form));
        if(Index==INDEX_NONE)return;
    }
    auto& E=V->Effects[Index];E.PersistentId=Key;E.VisualId=RogueAscensionArt::Name(Form);E.AscensionForm=int32(Form);
    E.bThornVine=E.bWorldVine=false;E.MasteryCell=E.CustomCell=INDEX_NONE;E.VineTarget.Reset();
    E.AscensionProgress=FMath::Clamp(NormalizedAge,0.f,1.f);E.bAscensionMirror=ProjectDirection(Direction).X<0.f;
    E.Origin=Position;E.Size=Size;E.Opacity=FMath::Clamp(Opacity,0.f,1.f);E.Follow.Reset();E.Facing=ERogueVFXFacing::Upright;E.bGround=false;E.Spin=0.f;
    V->Textures.AddUnique(RogueAscensionArt::Texture(Form));V->UpdateAscension(Index,Strength);
}
void ARogueVFXSystem::UpdateAscension(int32 Index,float Strength)
{
    auto& E=Effects[Index];URogueArtSpriteComponent* Sprite=Sprites[Index];const auto Form=RogueAscensionArt::EForm(E.AscensionForm);
    const int32 Frame=FMath::Clamp(FMath::FloorToInt(E.AscensionProgress*4.f),0,3);
    if(Frame!=E.Frame){E.Frame=Frame;++Counters.FrameChanges;}
    const FVector2D Size=RogueAscensionArt::Configure(Sprite,Form,E.Size.X,E.Size.Y,Frame);
    if(Size.IsNearlyZero()){Sprite->SetVisibility(false);return;}
    const auto Region=RogueAscensionArt::Region(Form,Frame);
    Sprite->SetWorldRotation(URogueArtSpriteComponent::BillboardRotation());
    Sprite->SetWorldScale3D(FVector((E.bAscensionMirror?-1.f:1.f)*Size.X/100.f,Size.Y/100.f,1.f));
    Sprite->SetWorldLocation(E.Origin+URogueArtSpriteComponent::AnchorOffset(Size.X,Size.Y,Region.Anchor)+FVector(0,0,8.f));
    Sprite->SetTint(FLinearColor(1,1,1,E.Opacity*FMath::Clamp(Strength,0.f,1.f)));Sprite->SetVisibility(true);
}
void ARogueVFXSystem::MeleeThrust(const UObject* Context,FVector Start,FVector End,float Width,bool bCritical)
{
    if(auto* V=Get(Context))
    {
        const FVector Delta=End-Start;
        V->Emit(ERogueVFXSchool::Ares,0,(Start+End)*.5f,FVector2D(Delta.Size2D(),FMath::Max(12.f,Width)),.14f,true,Heading(Delta),.86f,1.f,0,FVector::ZeroVector,0,nullptr,.9f,false,1);
        if(bCritical) V->Emit(ERogueVFXSchool::Athena,1,End,FVector2D(48,48),.18f,false,0,.65f,1.1f,0,FVector::ZeroVector,0,nullptr,.9f,false,2);
    }
}
void ARogueVFXSystem::SwordSwipe(const UObject* Context,FVector Start,FVector Direction,float Reach,float HalfAngleDegrees,bool bCritical)
{
    if(auto* V=Get(Context))
    {
        // Authored right-facing crescent: the heading is committed at release,
        // while successive frames sweep the blade without spinning the sprite.
        const float ForwardOffset=FMath::Min(18.f,Reach*.10f);
        const FVector VisualOrigin=Start+Direction.GetSafeNormal2D()*ForwardOffset;
        const float Diameter=FMath::Max(40.f,(Reach-ForwardOffset)*2.f);
        const float ArcHeight=Diameter*FMath::Clamp(FMath::Sin(FMath::DegreesToRadians(HalfAngleDegrees)),.45f,1.f);
        V->Emit(ERogueVFXSchool::Athena,0,VisualOrigin,FVector2D(Diameter,ArcHeight),.24f,true,Heading(Direction),.92f,1.f,0,FVector::ZeroVector,0,nullptr,bCritical?1.f:.8f,false,4);
    }
}
void ARogueVFXSystem::OdynStrike(const UObject* Context,FVector Position,float Delay)
{
    URogueLightingSubsystem::Pulse(Context,Position,LightColor(ERogueVFXSchool::Zeus),330.f,.64f,.36f,Delay);
    if(auto* V=Get(Context))
        V->Emit(ERogueVFXSchool::Zeus,2,Position,FVector2D(260,360),.48f,false,0,1,1,0,FVector::ZeroVector,Delay,nullptr,.9f,false,8);
}
void ARogueVFXSystem::WeaponImpact(const UObject* Context,ERogueWeapon Weapon,FVector Position,bool bCritical)
{
    FRogueAudio::Play(Context,Weapon==ERogueWeapon::Staff?TEXT("ArcaneImpact"):Weapon==ERogueWeapon::Bow?TEXT("ArrowImpact"):Weapon==ERogueWeapon::Sword?TEXT("SwordImpact"):TEXT("SpearImpact"));
    if(auto* V=Get(Context))
    {
        const bool bStaff=Weapon==ERogueWeapon::Staff;
        const float Diameter=(bStaff?58.f:Weapon==ERogueWeapon::Bow?30.f:38.f)*(bCritical?1.28f:1.f);
        V->Emit(bStaff?ERogueVFXSchool::Hades:ERogueVFXSchool::Athena,1,Position,FVector2D(Diameter,Diameter),bStaff?.28f:.17f,false,0,.55f,1.05f,0,FVector::ZeroVector,0,nullptr,.85f,false,bStaff?3:2);
    }
}
void ARogueVFXSystem::Trail(const UObject* Context,ERogueVFXSchool School,FVector Position,FVector Direction,float Size)
{ if(auto* V=Get(Context)) V->Emit(School,3,Position,FVector2D(Size*1.8f,Size),.25f,true,Heading(Direction),1,.65f,0,-Direction.GetSafeNormal2D()*25.f,0,nullptr,.5f); }
void ARogueVFXSystem::Link(const UObject* Context,FName Id,FVector Start,FVector End,float Width)
{
    if(auto* V=Get(Context))
    {
        const FVector Delta=End-Start;
        const FVector2D Projected=ProjectDirection(Delta);
        const float ScreenAngle=FMath::RadiansToDegrees(FMath::Atan2(Projected.Y,Projected.X));
        V->Emit(SchoolForPower(Id),0,(Start+End)*.5f,FVector2D(FMath::Max(15.f,float(Projected.Size())),Width),.24f,false,ScreenAngle,1,1,0,FVector::ZeroVector,0,nullptr,.8f);
    }
}
void ARogueVFXSystem::PlayPower(const UObject* Context,FName Id,FVector P,float Radius,FVector Direction,AActor* Follow)
{
    auto* V=Get(Context); if(!V) return;
    if(Id==TEXT("EmberFan")||Id==TEXT("CinderTrail")||Id==TEXT("FaultLine")||Id==TEXT("GraniteRing")||
       Id==TEXT("MoonScythe")||Id==TEXT("PestilentBloom")||Id==TEXT("FrozenSpikes")||Id==TEXT("SearingBrand")||Id==TEXT("FrozenSpikesWarning"))
    {
        const float Duration=Id==TEXT("FrozenSpikesWarning")?.45f:Id==TEXT("SearingBrand")?.5f:Id==TEXT("MoonScythe")?.3f:.42f;
        V->EmitMastery(Id,P,Radius,Direction,Duration,Follow);
        return;
    }
    const auto* Mapping=FindPower(Id);
    const auto School=SchoolForPower(Id);
    const auto Style=Mapping?Mapping->Style:
        Id==TEXT("Blink")?ERogueVFXStyle::Souls:Id==TEXT("Roll")||Id==TEXT("SwiftStep")?ERogueVFXStyle::Wake:
        Id==TEXT("Phalanx")?ERogueVFXStyle::Shield:Id==TEXT("HexPulse")?ERogueVFXStyle::Vortex:ERogueVFXStyle::Wave;
    const float R=FMath::Clamp(Radius,12.f,1300.f), D=R*2.f, A=Heading(Direction);
    const bool bLegend=Id==TEXT("OlympianTempest")||Id==TEXT("EternalWinter")||Id==TEXT("Deluge")||Id==TEXT("ArmyOfForgotten")||Id==TEXT("ProcessionOfStyx");
    if(bLegend||Style==ERogueVFXStyle::Bolt||Style==ERogueVFXStyle::Wave||Style==ERogueVFXStyle::Vortex)
        URogueLightingSubsystem::Pulse(Context,P,LightColor(School),FMath::Clamp(R*1.5f,130.f,380.f),bLegend?.60f:.38f,bLegend?.40f:.28f);
    switch(Style)
    {
    case ERogueVFXStyle::Bolt:
        V->Emit(School,0,P+FVector(0,0,120),FVector2D(245,38),.25f,false,90,1,1,0,FVector::ZeroVector,0,nullptr,.84f);
        V->Emit(School,1,P,FVector2D(FMath::Min(150.f,D)),.32f,false,0,.7f,1.05f,0,FVector::ZeroVector,0,nullptr,.74f);
        if(bLegend) V->Emit(School,0,P+FVector(26,0,115),FVector2D(250,38),.24f,false,105,1,1,0,FVector::ZeroVector,.08f);
        break;
    case ERogueVFXStyle::Arc:
        V->Emit(School,1,P,FVector2D(D*.6f,D*.6f),.22f,false,A);
        break;
    case ERogueVFXStyle::Impact:
        V->Emit(School,1,P,FVector2D(D,D),.28f,false,A,.8f,1.05f);
        break;
    case ERogueVFXStyle::Field:
        V->EmitContour(Id,P,R,bLegend?1.0f:.7f,.55f,.9f,1.f);
        for(int I=0;I<2;++I)
        {
            const float Around=RogueRotation::CounterClockwise(I*180.f);
            const FVector Offset=FVector(R*.55f,0,0).RotateAngleAxis(Around+22.f,FVector::UpVector);
            V->Emit(School,Id==TEXT("Deluge")?0:3,P+Offset,FVector2D(FMath::Min(115.f,R*.65f),FMath::Min(95.f,R*.5f)),.65f,true,Around,.8f,1.f,0,FVector::ZeroVector,I*.035f,nullptr,.65f);
        }
        break;
    case ERogueVFXStyle::Shards:
        V->EmitContour(Id,P,R,.50f,.55f,.65f,1.f);
        for(int I=0;I<6;++I)
        {
            const FVector Out=FVector::ForwardVector.RotateAngleAxis(I*60.f+A,FVector::UpVector);
            V->Emit(School,0,P+Out*R*.2f,FVector2D(FMath::Min(125.f,R*.8f),FMath::Min(38.f,R*.22f)),.4f,true,I*60.f+A,.7f,1,0,Out*R*1.2f,0,nullptr,.75f);
        }
        break;
    case ERogueVFXStyle::Wave:
        V->EmitContour(Id,P,R,.58f,.58f,.65f,1.f);
        for(int I=-1;I<=1;++I) V->Emit(School,0,P+Direction.RotateAngleAxis(90,FVector::UpVector)*I*R*.3f,FVector2D(FMath::Min(235.f,D*.85f),FMath::Min(90.f,R*.4f)),.42f,true,A,.8f,1,0,Direction*R*.2f,FMath::Abs(I)*.035f,nullptr,.72f);
        break;
    case ERogueVFXStyle::Vortex:
        if(Id==TEXT("Undertow"))
        {
            V->EmitContour(Id,P,R,.75f,.58f,.55f,1.f);
            // Preserve the full ground pulse without stretching upright foam
            // into a screen-high column. The square source cells keep their
            // aspect ratio; three small crests travel out across the water.
            const float FoamSize=FMath::Min(160.f,D*.24f),FoamDuration=.68f;
            for(int I=0;I<3;++I)
            {
                const FVector Out=FVector::ForwardVector.RotateAngleAxis(RogueRotation::CounterClockwise(I*120.f+30.f),FVector::UpVector);
                V->Emit(School,3,P+Out*R*.3f,FVector2D(FoamSize,FoamSize),FoamDuration,true,0,.55f,1.f,0,Out*(R*.5f/FoamDuration),I*.035f,nullptr,.4f);
            }
        }
        else
        {
            V->EmitContour(Id,P,R,.75f,.58f,1.f,.55f);
            for(int I=0;I<3;++I) V->Emit(School,3,P,FVector2D(FMath::Min(180.f,D*.8f)),.68f,true,RogueRotation::CounterClockwise(I*120.f),1.f,.6f,-55,FVector::ZeroVector,I*.035f,nullptr,.45f);
        }
        break;
    case ERogueVFXStyle::Shield:
        V->Emit(School,3,P+FVector(0,0,R*.2f),FVector2D(D,D),.65f,false,0,.85f,1.05f,0,FVector::ZeroVector,0,Follow,.65f);
        if(Id==TEXT("Bulwark")||Id==TEXT("Breakwater")) V->Emit(School,3,P+FVector(0,0,18),FVector2D(D*.8f,D*.8f),.6f,false,180,.8f,1,0,FVector::ZeroVector,.05f,Follow,.4f);
        break;
    case ERogueVFXStyle::Heal:
        for(int I=-1;I<=1;++I) V->Emit(School,3,P+FVector(I*18,0,10),FVector2D(46,65),.65f,false,0,.7f,1,0,FVector(0,0,60),FMath::Abs(I)*.08f,Follow,.65f);
        if(Id==TEXT("UnbrokenOath")) V->Emit(School,2,P,FVector2D(D,D),.6f,true,0,.6f,1,0,FVector::ZeroVector,0,nullptr,.5f);
        break;
    case ERogueVFXStyle::Gate:
        V->Emit(School,2,P,FVector2D(D,D),.7f,true,0,.6f,1,0,FVector::ZeroVector,0,nullptr,.65f);
        V->Emit(School,3,P,FVector2D(D*.75f,D),.65f,false,0,.7f,1,0,FVector(0,0,24),.08f,nullptr,.65f);
        break;
    case ERogueVFXStyle::Souls:
        for(int I=0;I<(bLegend?3:2);++I) V->Emit(School,3,P+FVector((I-.5f)*18,0,0),FVector2D(D*.55f,D*.85f),.7f,false,0,.7f,1,0,FVector(I*10,0,55),I*.07f,nullptr,.65f);
        break;
    case ERogueVFXStyle::Fan:
        for(int I=-1;I<=1;++I) V->Emit(School,0,P,FVector2D(D,R*.35f),.32f,true,A+I*25.f,.6f,1,0,Direction.RotateAngleAxis(I*25.f,FVector::UpVector)*R*.3f,0,Follow,.65f);
        break;
    case ERogueVFXStyle::Wake:
        V->Emit(School,3,P,FVector2D(D,R*.7f),.5f,true,A,1,.8f,0,-Direction*35.f,0,nullptr,.6f);
        // GlacialTrail and Riptide are circular damage pulses; the floor layer preserves that footprint.
        if(Id==TEXT("GlacialTrail")||Id==TEXT("Riptide")) V->Emit(School,2,P,FVector2D(D,D),.5f,true,A,.8f,1,0,FVector::ZeroVector,0,nullptr,.45f);
        break;
    case ERogueVFXStyle::Time:
        V->EmitContour(Id,P,R,.9f,.58f,.92f,1.f);
        V->Emit(School,2,P,FVector2D(95.f,125.f),.9f,false,0,.9f,1.f,0,FVector::ZeroVector,0,nullptr,.72f,true);
        break;
    }
}
