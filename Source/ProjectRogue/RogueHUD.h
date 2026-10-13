#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RogueTypes.h"
#include "RogueGearLayout.h"
#include "RogueKeywords.h"
#include "RoguePowerScrollMarkerMotion.h"
#include "RogueQuestNavigation.h"
#include "RogueLaunchFlow.h"
#include "RogueUITheme.h"
#include "RogueHUD.generated.h"

class URogueCharacterDefinition;

class ARogueGameMode;
class URogueProgression;
class URogueSettings;
class UFont;
class UFontFace;
class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class URogueAnimationProfile;
struct FRogueItem;

/** Native, resolution-independent menus and combat overlay. */
UCLASS(Config=Game)
class PROJECTROGUE_API ARogueHUD : public AHUD
{
    GENERATED_BODY()
    friend class URogueHostVisualAudit;
    friend class URogueScarcityVisualAudit;
    friend class URogueRefinementPickupAudit;
    friend class URogueUnifiedUIAuditSubsystem;
    friend class URogueLaunchAuditSubsystem;
    friend class URogueSettingsMenuAudit;

public:
    UPROPERTY(EditAnywhere, Config, Category="Launch Menu") FString MainMenuTitle = TEXT("Chronicles of Styx");
    UPROPERTY(EditAnywhere, Config, Category="Launch Menu") float MainMenuTitleSize = 62.f;
    UPROPERTY(EditAnywhere, Config, Category="Launch Menu") FLinearColor MainMenuTitleColor = FLinearColor(.95f,.9f,.8f,1.f);
    UPROPERTY(EditAnywhere, Config, Category="Launch Menu") FVector2D MainMenuTitleCenter = FVector2D(1090,145);
    UPROPERTY(EditAnywhere, Config, Category="Launch Menu") TSoftObjectPtr<UFontFace> MainMenuTitleFont;
    UPROPERTY(EditAnywhere, Config, Category="Launch Menu") FString StudioText = TEXT("Drugstore Studios");
    bool HandleLaunchInput(float DeltaTime);
    bool IsLaunchInputBlocked() const;
    bool IsLaunchSettingsOpen() const { return bLaunchSettings; }
    ERogueLaunchPhase GetLaunchPhase() const;
    float GetLaunchPhaseElapsed() const;
    float GetLaunchSceneTime() const;
    float GetLaunchRiseProgress() const;
    float GetLaunchLobbyFadeOpacity() const;
    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName BoxName) override;
    virtual void NotifyHitBoxRelease(FName BoxName) override;
    // Canvas hitboxes/drawing are local to the constrained camera view. Mouse
    // input and engine click dispatch use full viewport pixels.
    FVector2D CanvasToScreen(FVector2D Position) const { return Position + CanvasScreenOrigin; }
    FVector2D ScreenToCanvas(FVector2D Position) const { return Position - CanvasScreenOrigin; }
    const FHUDHitBox* GetHitBoxAtScreenCoordinates(FVector2D Position, bool bConsumingInput = false) const;
    bool IsStartupTelemetryPromptOpen() const;
    bool IsStartupTelemetryInputBlocked() const;
    bool HandleStartupTelemetryInput();
    void SetPreparationTab(int32 Tab);
    FName GetDestinationPreviewMapId() const { return DestinationPreviewMap; }
    void ResetDestinationPreview() { DestinationPreviewMap=NAME_None; }
    void StepDestination(int32 Direction);
    bool HandleDestinationInput();
    void HandlePointerFeedback();
    int32 GetPreparationTab() const { return PreparationTab; }
    int32 GetRunOverviewTab() const { return RunOverviewTab; }
    void ResetRunOverview();
    void SetRunOverviewTab(int32 Tab);
    bool NavigateRunOverviewBack();
    bool HandleEvolutionInput();
    void ClearRunOverviewFocus();
    bool HasAllUIArt() const
    {
        for(FName Name:{FName(TEXT("StonePanel")),FName(TEXT("BlessingCard")),FName(TEXT("Button")),
            FName(TEXT("Ornaments")),FName(TEXT("PowerIcons")),FName(TEXT("CharacterPortraits")),
            FName(TEXT("TalentHoplite")),FName(TEXT("TalentHecate")),FName(TEXT("TalentAtalanta")),FName(TEXT("TalentWolf")),
            FName(TEXT("AscensionGoddessLeft")),FName(TEXT("AscensionGoddessRight")),FName(TEXT("MenuShrine")),
            FName(TEXT("MenuOptions")),FName(TEXT("MenuReroll")),FName(TEXT("MenuBanish")),FName(TEXT("MenuLock")),FName(TEXT("MenuCrest")),FName(TEXT("AscensionTreeScene"))})
            if(!UIArt.FindRef(Name)) return false;
        return TalentLockedMaterials.Num()==5 && HasWayfarerArt() && HasUIThemeArt();
    }
    bool HasUIThemeArt() const
    {
        for(FName Name:{FName(TEXT("ThemePanelFrame")),FName(TEXT("ThemeMenuBanner")),FName(TEXT("ThemeButtonFrame")),
            FName(TEXT("ThemeTraitDiamond")),FName(TEXT("ThemeEquipmentSlot"))})
            if(!UIArt.FindRef(Name))return false;
        return true;
    }
    bool HasImportedFonts() const;
    bool HasChronicleArt() const { return IsValid(ChronicleMeters); }
    bool HasWayfarerArt() const;
    int32 GetTextOverflowCount() const { return TextOverflowCount; }
    FBox2D GetObjectiveHUDRect() const { return ObjectiveHUDRect; }
    FBox2D GetExperienceHUDRect() const { return FBox2D(FVector2D(100,885),FVector2D(1340,897)); }
    FBox2D GetTimerHUDRect() const { return FBox2D(FVector2D(656,8),FVector2D(784,62)); }
    FBox2D GetRunObolsHUDRect() const { return FBox2D(FVector2D(1234,211),FVector2D(1370,253)); }
    const TArray<FRoguePowerScrollMarkerVisual>& GetPowerScrollMarkerVisuals() const { return ScrollMarkerMotion.Visuals; }
    bool ChooseGift(int32 Choice);
    void HandleGiftInput();
    void HandleWorldChoiceInput();
    FName GetArmedGiftAction() const { return ArmedGiftAction; }
    FName GetUpgradeCharacterId() const { return UpgradeCharacterId; }
    int32 GetGiftFocus() const { return GiftFocus; }
    int32 GetGiftHover() const { return GiftHover; }
    bool IsPauseSettingsOpen() const { return bPauseSettings; }
    void ClosePauseSettings();
    bool IsSettingsMenuOpen() const;
    bool HandleSettingsInput();
    void ResetSettingsMenu();
    void SettingsBack();
    bool IsTalentTreeOpen() const;
    void HandleTalentInput(float DeltaTime);
    bool HandleGearInput(float DeltaTime);
    bool HandleDealerInput(float DeltaTime);
    bool HandleQuestInput(float DeltaTime);
    bool HandleCharacterMenuInput();
    bool HandleResultsInput();
    void SelectInventoryItem(const FGuid& ItemId);
    FGuid GetSelectedInventoryItemId() const { return SelectedItemId; }
    int32 GetSelectedCraftAffix() const { return CraftAffix; }
    bool UpdateKeywordInspection(bool bAltDown,bool bFocused);
    bool IsKeywordInspectionActive() const { return bKeywordInspect; }
    bool IsKeywordSourceCaptured() const { return bKeywordInspect&&!bKeywordAwaitingSource; }
    bool IsKeywordInputBlocked() const;
    void ClearKeywordInspection();
    int32 GetKeywordDepth() const { return KeywordHistory.Entries.Num(); }
    FName GetInspectedKeyword() const { return KeywordHistory.Current(); }
    FName GetKeywordCharacter() const { return KeywordCharacter; }
    bool FindKeywordHit(FName KeywordId,FName& HitId,FVector2D& ScreenPosition) const;

private:
    bool bTriedLaunchArt = false;
    UPROPERTY() TObjectPtr<UFont> LaunchTitleFont;
    UPROPERTY() TObjectPtr<UFontFace> LaunchTitleFace;
    bool DrawLaunchScreen();
    void DrawLaunchLobbyFade();
    bool HandleLaunchClick(FName Id);
    void DrawLaunchSettingsFocus();
    bool bLaunchSettings = false;
    int32 LaunchFocus = 0;
    bool bLaunchKeyboardFocus = false;
    FVector2D LaunchParallax = FVector2D::ZeroVector;
    FVector2D LaunchLastPointer = FVector2D(-1000,-1000);
    int32 LaunchSettingsFocus = 0;
    TMap<FName,FBox2D> LaunchSettingsRegions;
    int32 LaunchHeldVerticalAxis = 0;
    bool bLaunchInputDrain = false;
    uint64 LaunchActionFrame = MAX_uint64;
    friend class FRogueRunOverviewNavigationTest;
    friend class URogueRunUpgradeAudit;
    friend class URogueForgeSalvageAudit;
    FRoguePowerScrollMarkerMotion ScrollMarkerMotion;
    friend class URogueCrossroadsAudit;
    int32 MenuTheme=INDEX_NONE;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> MenuSceneMaterials;
    void DrawMenuBackdrop(int32 Theme);
    void MenuHeading(const FString& Title,const FString& Detail=FString(),float CenterX=720.f,float Top=12.f,float Width=720.f);
    void SelectionBannerArt(float CenterX,float Top,float Width,bool bHasDetail);
    void SelectionDiamondFrame(float X,float Y,float Size,bool bSelected=false);
    void DrawBackdropArtCover(FName Name,FVector2D UV=FVector2D::ZeroVector,FVector2D UVSize=FVector2D(1,1));
    FName DestinationPreviewMap=NAME_None;
    FName DestinationPreviousArt=NAME_None;
    double DestinationChangedAt=0;
    void DrawFruitInteraction(ARogueGameMode* Game);
    void DrawScarcityArtAudit();
    void DrawSanctuaryDealer(URogueProgression*);
    void HandleDealerClick(const FString&,URogueProgression*);
    void RefreshDealerView(URogueProgression*);
    int32 DealerSelectedOffer=0,DealerRingReplacementSlot=6,DealerHoveredOffer=INDEX_NONE,DealerViewObols=-1,DealerViewItemCount=-1;
    FName DealerCharacterId;
    FString DealerStatus;
    FGuid DealerViewedRotation,DealerViewRotation;
    UPROPERTY() TObjectPtr<URogueProgression> DealerCharacterView;
    void DrawQuestJournal(URogueProgression*);
    bool HandleQuestClick(const FString&,URogueProgression*);
    void RefreshQuestBoard(URogueProgression*);
    const TArray<FRogueQuestCategoryDefinition>& QuestCategories() const;
    bool StepQuestCategory(int32 Direction,URogueProgression*);
    int32 QuestCategory=1;
    int32 QuestPage=0;
    int32 QuestChapterFirst=0;
    // Populated only by the transient render audit, never by catalog/save loading.
    TArray<FRogueQuestCategoryDefinition> QuestAuditCategories;
    friend class URogueQuestMasteryAudit;
    friend class URogueQuestBoardAudit;
    FName SelectedQuest;
    FName FocusedQuest,HoveredQuest;
    bool bQuestKeyboardFocus=false;
    FVector2D QuestLastPointer=FVector2D(-1000,-1000);
    FIntPoint QuestHeldDirection=FIntPoint::ZeroValue;
    float QuestRepeatDelay=0.f;
    friend class URogueHUDRefinementAudit;
    friend class URogueArtPreviewSubsystem;
    friend class FRogueKeywordInputTest;
    friend class URogueKeywordValidationSubsystem;
    bool bKeywordInspect=false;
    bool bKeywordAwaitingSource=false;
    bool bKeywordAltDown=false;
    bool bKeywordDismissed=false;
    bool bKeywordDrainInput=false;
    bool bDrawingKeywordInspector=false;
    bool bKeywordCaptureSuppressed=false;
    int32 KeywordSourceIndex=INDEX_NONE;
    TArray<FRogueKeywordSource> KeywordSources;
    TArray<FRogueKeywordSource> LastKeywordSources;
    FRogueKeywordSource FrozenKeywordSource;
    FRogueKeywordHistory KeywordHistory;
    FString KeywordScreen;
    FString LastKeywordScreen;
    TMap<FName,FName> KeywordHitIds;
    TMap<FName,FBox2D> KeywordHitBounds;
    FString KeywordContext;
    FName KeywordCharacter;
    ERogueWeapon KeywordWeapon=ERogueWeapon::Spear;
    float KeywordSourceScroll=0.f,KeywordSourceMaxScroll=0.f;
    float KeywordChildScroll=0.f,KeywordChildMaxScroll=0.f;
    FBox2D KeywordRootBounds=FBox2D(ForceInit),KeywordChildBounds=FBox2D(ForceInit);
    FBox2D KeywordTextClip=FBox2D(ForceInit);
    FBox2D KeywordSourceClip=FBox2D(ForceInit);
    FRogueGearRegion FrozenKeywordGearRegion;
    void BeginKeywordFrame();
    void EndKeywordFrame();
    FString KeywordScreenIdentity() const;
    void BeginKeywordSource(FName Id,const FString& Title,FBox2D Bounds,const FString& Text=FString());
    void EndKeywordSource() { KeywordSourceIndex=INDEX_NONE; }
    void CaptureKeywordText(const FString& Text);
    void KeywordSpan(FName Id,FBox2D Bounds);
    bool HandleKeywordClick(FName Id);
    void DrawKeywordInspector();
    float MeasureKeywordTextHeight(const FString& Text,float Width,float Size,bool bDisplay=false) const;
    void DrawKeywordScrollText(const FString& Text,FBox2D Bounds,float& Scroll,float& MaxScroll);
    friend class URogueUIValidationSubsystem;
    friend class URogueRefinementValidationSubsystem;
    friend class URogueTalentValidationSubsystem;
    friend class URogueGearValidationSubsystem;
    friend class URogueChronicleValidationSubsystem;
    int32 ResultsTab=0;
    int32 ResultsPage=0;
    int32 ResultsSelection=0;
    int32 ResultsDetailPage=0;
    bool bResultsKeyboardFocus=false;
    FVector2D ResultsLastPointer=FVector2D(-1000,-1000);
    FGuid ResultsRunId;
    bool bReportCopied=false;
    UPROPERTY() TObjectPtr<UTexture2D> ChronicleMeters;
    void ChronicleMeter(float X,float Y,float W,float H,float Ratio,bool bHealth);
    void HandleResultsClick(const FString& Id);
    UPROPERTY() TObjectPtr<URogueProgression> GearView;
    UPROPERTY() TObjectPtr<URogueProgression> GearOwner;
    FName InspectedCharacterId;
    FName CharacterPreviewId;
    int32 CharacterRosterPage=0;
    bool bCharacterKeyboardFocus=false;
    FVector2D CharacterLastPointer=FVector2D(-1000,-1000);
    TArray<FRogueGearRegion> GearRegions;
    FGuid AnvilItemId;
    int32 RingReplacementSlot=6;
    bool bGearReadOnly=false;
    bool bGearForge=false;
    int32 ForgeTab=0;
    bool bSalvageHammer=false;
    bool bSalvageClickDrain=false;
    FGuid ConfirmSalvageItemId;
    uint64 LastSalvageActionFrame=MAX_uint64;
    bool bCraftPoolOpen=false;
    bool bGearDragPending=false;
    bool bGearDragging=false;
    FName GearDragCharacter;
    FGuid GearDragItem;
    int32 GearDragSlot=INDEX_NONE;
    FVector2D GearDragStart=FVector2D::ZeroVector;
    FGuid TooltipItemId;
    float TooltipScroll=0.f;
    float TooltipMaxScroll=0.f;
    FBox2D GearTooltipBounds=FBox2D(ForceInit);
    FString GearStatus;
    float GearStatusTime=0.f;
    int32 GiftFocus = 0;
    FName ArmedGiftAction;
    FName UpgradeCharacterId;
    FString SanctuaryUpgradeStatus;
    uint64 LastDifficultyTransactionFrame = MAX_uint64;
    FString GiftActionStatus;
    double GiftActionStatusUntil=0.;
    int32 GiftHover = INDEX_NONE;
    bool bGiftKeyboardFocus = false;
    FVector2D GiftLastPointer = FVector2D(-1000,-1000);
    TArray<int32> PresentedGiftChoices;
    TArray<ERogueRarity> PresentedGiftRarities;
    uint64 LastGiftAcceptedFrame = MAX_uint64;
    int32 PreparationTab = 0;
    int32 RunOverviewTab = 0;
    bool bEvolutionSelectionOpen=false;
    FName SelectedEvolutionParent;
    int32 EvolutionFocus=0;
    bool bEvolutionKeyboardFocus=false;
    int32 OverviewParentTab = 0;
    int32 OverviewSchool = 0;
    int32 OverviewPowerPage = 0;
    int32 SelectedItem = INDEX_NONE;
    int32 ItemPage = 0;
    int32 InventoryFilter = 0;
    int32 InventorySort = 0;
    int32 InventoryRarity = 0;
    bool bFavoritesOnly = false;
    FGuid SelectedItemId;
    int32 ComparisonPage = 0;
    int32 CraftAffix = INDEX_NONE;
    int32 CraftPoolPage = 0;
    int32 SelectedTalent = INDEX_NONE;
    int32 PendingTalentPurchase = INDEX_NONE;
    bool bTalentKeyboardFocus = false;
    int32 ConfirmSalvage = INDEX_NONE;
    bool bPauseSettings = false;
    bool bTelemetrySettings = false;
    FName DraggedSetting;
    FName FocusedSetting;
    int32 SettingsPage = -1;
    int32 SettingsFocus = 0;
    int32 SettingsResolutionPage = 0;
    bool bSettingsKeyboardFocus = false;
    bool bSettingsInputDrain = false;
    bool bSettingsQuitConfirm = false;
    uint64 SettingsActionFrame = MAX_uint64;
    int32 SettingsHeldAxis = 0;
    double SettingsRepeatAt = 0.;
    FVector2D SettingsLastPointer = FVector2D(-1000,-1000);
    FVector2D SettingsOrigin = FVector2D::ZeroVector;
    float SettingsScale = 1.f;
    TArray<FName> SettingsActions;
    TMap<FName,FBox2D> SettingsRegions;
    TMap<FName,FBox2D> SettingsSliderTracks;
    TMap<FName,FString> SettingsHelp;
    int32 WorldChoiceFocus = 0;
    bool WorldChoiceKeyboardFocus = false;
    FVector2D WorldChoiceLastPointer = FVector2D(-1000,-1000);
    uint64 LastWorldChoiceAcceptedFrame = MAX_uint64;
    TArray<int32> PresentedWorldChoices;
    bool bConfirmRespec = false;
    bool bTriedIconAtlas = false;
    bool bTriedUIArt = false;
    bool bTalentViewInitialized = false;
    bool bTalentDragging = false;
    bool bTalentPanPending = false;
    float TalentZoom = .95f;
    FVector2D TalentPan = FVector2D::ZeroVector;
    FVector2D TalentLastPointer = FVector2D::ZeroVector;
    FVector2D TalentPressPointer = FVector2D::ZeroVector;
    float UIScale = 1.f;
    float ReadingScale = 1.f;
    float TextDPI = 1.f;
    FVector2D UIOrigin = FVector2D::ZeroVector;
    FVector2D CanvasScreenOrigin = FVector2D::ZeroVector;
    FVector2D Pointer = FVector2D(-1000.f, -1000.f);
    TMap<FName,FBox2D> BuildHoverRegions;
    FName BuildHoverId;
    FBox2D BuildTooltipBounds=FBox2D(ForceInit),BuildHoverSource=FBox2D(ForceInit);
    float BuildTooltipScroll=0.f,BuildTooltipMaxScroll=0.f;
    FString BuildTooltipText;
    bool bTriedFonts = false;
    int32 TextOverflowCount = 0;
    UPROPERTY() TObjectPtr<UFont> UIFont;
    UPROPERTY() TObjectPtr<UFont> DisplayFont;
    UPROPERTY() TObjectPtr<UFontFace> BodyFontFace;
    UPROPERTY() TObjectPtr<UFontFace> DisplayFontFace;
    UPROPERTY() TObjectPtr<UTexture2D> IconAtlas;
    UPROPERTY() TObjectPtr<UTexture2D> RelicIconAtlas;
    UPROPERTY() TMap<FName, TObjectPtr<UTexture2D>> UIArt;
    UPROPERTY() TMap<FName, TObjectPtr<UMaterialInterface>> TalentLockedMaterials;
    UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> QuestIconMutedMaterials;
    UPROPERTY() TObjectPtr<UMaterialInterface> PixelIconMaterial;
    UPROPERTY() TMap<FString,TObjectPtr<UMaterialInstanceDynamic>> PixelIconInstances;
    UPROPERTY() TObjectPtr<UMaterialInterface> ScrollOutlineMaterial;
    UPROPERTY() TMap<int64,TObjectPtr<UMaterialInstanceDynamic>> ScrollOutlineInstances;
    UPROPERTY() TObjectPtr<UMaterialInterface> SpringIconMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> SpringMarkerOutlineMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SpringMarkerOutlineInstance;
    uint64 SpringMarkerOutlineDrawFrame=0;
    UPROPERTY() TMap<uint32,TObjectPtr<UMaterialInstanceDynamic>> SpringIconInstances;
    uint64 SpringIconDrawFrame=0;
    int32 SpringIconDrawCount=0;
    FBox2D SpringIconLastBounds=FBox2D(ForceInit);
    // Most recent draw path per cell, also checked by packaged visual audits.
    uint32 SampledIconCells=0;
    uint32 FallbackIconCells=0;
    uint32 SampledScarcityIconCells=0;
    uint32 FallbackScarcityIconCells=0;
    UPROPERTY() TMap<FName, TObjectPtr<URogueAnimationProfile>> PortraitProfiles;
    mutable TArray<int32> CachedVisibleItems;
    mutable int32 CachedInventoryCount = INDEX_NONE;
    mutable int32 CachedFilter = INDEX_NONE;
    mutable int32 CachedSort = INDEX_NONE;
    mutable int32 CachedRarity = INDEX_NONE;
    mutable bool bCachedFavorites = false;

    ARogueGameMode* Mode() const;
    URogueProgression* Profile() const;
    URogueSettings* Settings() const;
    const TArray<int32>& VisibleInventory(URogueProgression* Progression) const;
    void Rect(float X, float Y, float W, float H, FLinearColor Color);
    void LoadUIArt();
    void Art(FName Name, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
    void ArtRegion(FName TextureName, FVector2D UV, FVector2D UVSize, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
    void SpringIcon(float X,float Y,float W,float H,FLinearColor Tint=FLinearColor::White);
    void ArtFrame(FName TextureName, float SourceInset, float BorderSize, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
    void Ornament(int32 Index, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
    void PowerIcon(int32 Index, float X, float Y, float Size, FLinearColor Tint = FLinearColor::White);
    bool SampledMasteryIcon(int32 Cell,float X,float Y,float Size,FLinearColor Tint,bool bDiamond=false,bool bMuted=false);
    void SampledPowerAtlasIcon(FName AtlasName,int32 Cell,int32 Columns,float X,float Y,float Size,FLinearColor Tint,bool bDiamond);
    void PixelIconFrame(float X,float Y,float Size,bool bEmphasized=false);
    void ThemeFrame(ERogueUIFrameRole FrameRole,float X,float Y,float W,float H,bool bHover=false,bool bSelected=false,bool bEnabled=true,
        FLinearColor Accent=FLinearColor(.70f,.48f,.23f,1),bool bFill=true,FLinearColor ArtTint=FLinearColor::White);
    void ThemeSlotRim(float X,float Y,float Size,FLinearColor Rarity,bool bFocused=false);
    void TraitDiamondFrame(float X,float Y,float Size,bool bFocused=false);
    void DiamondPowerIcon(int32 Index, float X, float Y, float Size, FLinearColor Tint = FLinearColor::White);
    static bool TalentIconRegion(int32 CatalogIndex, FName& TextureName, FVector2D& UV, FVector2D& UVSize);
    void TalentIcon(int32 CatalogIndex, float X, float Y, float Size, FLinearColor Tint = FLinearColor::White, float Desaturation = 0.f);
    void TalentFrame(bool bKeystone, bool bOwned, bool bSelected, float X, float Y, float Size, FLinearColor Tint = FLinearColor::White);
    void DeityName(int32 School, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
    void TalentBackdrop(int32 CharacterIndex, float X, float Y, float W, float H);
    void CharacterPortrait(FName CharacterId, float X, float Y, float W, float H);
    void Border(float X, float Y, float W, float H, FLinearColor Color, float Thickness = 1.f);
    void Line(float X1, float Y1, float X2, float Y2, FLinearColor Color, float Thickness = 1.f);
    void LoadFonts();
    float MeasureLineHeight(float Size, bool bDisplay = false) const;
    float MeasureLabel(const FString& Value, float Size, bool bDisplay = false) const;
    float Label(const FString& Value, float X, float Y, float Size, FLinearColor Color, float MaxWidth = 0.f, bool bCentered = false, float MaxHeight = 0.f, bool bDisplay = false, bool bSignedValues = false);
    void Button(FName Id, const FString& Value, float X, float Y, float W, float H, bool bEnabled = true, bool bPrimary = false);
    void Bar(float X, float Y, float W, float H, float Ratio, FLinearColor Color);
    void Panel(float X, float Y, float W, float H, bool bHighlight = false);
    void SelectionFrame(float X,float Y,float W,float H,bool bHover=false,bool bSelected=false,bool bEnabled=true,
        FLinearColor Accent=FLinearColor(.70f,.48f,.23f,1),float Bevel=3.f,bool bFill=true);
    void SelectionPowerIcon(int32 Index,float X,float Y,float Size,bool bHover=false,bool bSelected=false,FLinearColor Accent=FLinearColor(.70f,.48f,.23f,1));
    void SelectionChoiceHeader(const FString& Title,const FString& Detail=FString());
    void DrawCustomCursor();
    FName CursorHitAt(FVector2D ScreenPosition) const;
    bool IsCursorUndoTarget(FName Hit) const;
    FName CursorHover=NAME_None;
    FVector2D CursorLastPosition=FVector2D(-1000,-1000);
    bool bCursorHoverPrimed=false;
    // Transient visual review only; production always uses the real pointer.
    int32 CursorAuditState=0;
    FVector2D CursorAuditPosition=FVector2D::ZeroVector;
    int32 CursorDrawState=0;
    uint64 CursorDrawFrame=0;
    void DrawPreparation(ARogueGameMode* Game, URogueProgression* Progression);
    void DrawSanctuary(ARogueGameMode* Game);
    void DrawSettings(bool bFromPause = false);
    void DrawGroundItemLabels();
    void DrawTelemetrySettings();
    void DrawStartupTelemetryPrompt();
    bool HandleStartupTelemetryClick(FName Id);
    int32 StartupTelemetryFocus = INDEX_NONE;
    bool bStartupTelemetryInputDrain = false;
    uint64 StartupTelemetryDecisionFrame = MAX_uint64;
    void HandleSettingsDrag();
    bool HandleSettingClick(FName Id);
    void SetSettingFromPointer(FName Id);
    void DrawCharacters(URogueProgression* Progression);
    void ResetCharacterPreview();
    void StepCharacterPreview(int32 Direction);
    void StepCharacterRosterPage(int32 Direction);
    bool HandleCharacterMenuClick(const FString& Id, URogueProgression* Progression);
    void DrawCharacterIdle(const URogueCharacterDefinition* Character,float FootX,float FootY,float MaxWidth,float MaxHeight,float Time,FLinearColor Tint=FLinearColor::White);
    void DrawSanctuaryDifficulty(URogueProgression* Progression);
    void DrawSanctuaryBlessingUpgrades(URogueProgression* Progression);
    void HandleSanctuaryUpgradeClick(const FString& Id,URogueProgression* Progression);
    void BlessingActionIcon(FName Action,float X,float Y,float Size,FLinearColor Color);
    void DrawBlessingActions(ARogueGameMode* Game);
    void HandleBlessingAction(FName Action);
    bool HandleBlessingCard(int32 Choice);
    void DrawForge(URogueProgression* Progression);
    void SetForgeTab(int32 Tab);
    bool IsSalvageOpen() const;
    void ResetSalvageMode();
    void DrawSalvage(URogueProgression* Account);
    void DrawSalvageOverlay();
    void DrawSalvageHammer(float X,float Y,float Size,FLinearColor Tint=FLinearColor::White);
    bool HandleSalvageClick(const FString& Id);
    void HammerSalvageItem(const FGuid& ItemId);
    void FinishSalvageMutation();
    void Portrait(FName ProfileId, float X, float Y, float W, float H);
    void Meander(float X, float Y, float W, FLinearColor Color);
    void InvalidateInventoryView() { CachedInventoryCount = INDEX_NONE; }
    void Icon(FName Name, float X, float Y, float Size, FLinearColor Tint = FLinearColor::White);
    void DrawEmbark(ARogueGameMode* Game, URogueProgression* Progression);
    void DrawInventory(URogueProgression* Progression);
    URogueProgression* EquipmentView();
    void RefreshEquipmentView(bool bRefreshHero=false);
    void BrowseEquipmentCharacter(int32 Direction);
    bool IsGearOpen() const;
    void CancelGearDrag();
    void CompleteGearDrop(FVector2D Position);
    void HandleGearClick(const FString& Id);
    void EquipInspectedItem(const FGuid& ItemId,int32 Slot=INDEX_NONE);
    bool PlaceOnAnvil(const FGuid& ItemId);
    int32 GearReplacementSlot(const FRogueItem& Item) const;
    const FRogueGearRegion* GearRegionAt(FVector2D Position) const;
    void DrawGearCollection(URogueProgression* View);
    void DrawGearCharacterHeader(URogueProgression* View,float X,float W,bool bCompact);
    void DrawGearSlots(URogueProgression* View);
    void DrawGearOverlay();
    void DrawGearTooltip(URogueProgression* View,const FRogueGearRegion& Region,const FString& Context=FString());
    void EquipmentSymbol(int32 Index,float X,float Y,float W,float H,FLinearColor Tint=FLinearColor::White);
    void DrawNearbyInteractionPrompt(ARogueGameMode* Game);
    void DrawDescentPoolFade(ARogueGameMode* Game);
    void DrawTalents(URogueProgression* Progression);
    TArray<int32> TalentBranchNodes() const;
    void FocusTalent(bool bResetZoom = false);
    void FitTalentBranch();
    void ZoomTalents(float Factor, FVector2D Anchor);
    void ClampTalentPan();
    void StepTalent(int32 Direction);
    void HandleTalentClick(const FString& Id, URogueProgression* Progression, bool bReadOnly);
    void DrawPlaying(ARogueGameMode* Game);
    void DrawPowerScrollMarkers(ARogueGameMode* Game);
    void DrawMinimap(ARogueGameMode* Game);
    void DrawWayfarerVitals(ARogueGameMode* Game);
    void WayfarerProgressBar(float X,float Y,float W,float H,float Fraction);
    void WayfarerTexturedWell(UTexture2D* Texture,const FIntRect& Source,const TArray<FVector2D>& Contour,FLinearColor Tint,float Fraction=1.f);
    float ObjectiveHeaderOffset(const ARogueGameMode* Game) const;
    FBox2D ObjectiveHUDRect=FBox2D(ForceInit);
    void WayfarerRegion(const FIntRect& Region,float X,float Y,float W,float H,FLinearColor Tint=FLinearColor::White);
    void DrawOverheadHealthBars(ARogueGameMode* Game);
    void DrawWardenWarnings(ARogueGameMode* Game);
    void DrawRunOverview(ARogueGameMode* Game, URogueProgression* Progression);
    void DrawEvolutionChoices(ARogueGameMode* Game);
    void DrawEvolutionNotice(ARogueGameMode* Game);
    void DrawRunPowers(ARogueGameMode* Game);
    void DrawRunPowerTooltip(ARogueGameMode* Game);
    void DrawRunEquipment(ARogueGameMode* Game, URogueProgression* Progression);
    void DrawBoons(ARogueGameMode* Game);
    void DrawWorldInteraction(ARogueGameMode* Game);
    void DrawPause();
    void DrawResults(ARogueGameMode* Game);
    void DrawItemDetails(const FRogueItem& Item, float X, float Y, float W, const FString& Caption);
    void DrawCornerOrnament(float X, float Y, float W, float H);
};
