#include "RogueUnboundValidationSubsystem.h"
#include "RogueGameMode.h"
#include "RogueHero.h"
#include "RogueEnemy.h"
#include "RogueWarningSigil.h"
#include "RogueArtSpriteComponent.h"
#include "RogueSpriteComponent.h"
#include "RogueSettings.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "CoreGlobals.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShaderPrecompileMode.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"

void URogueUnboundValidationSubsystem::TickFissure(float)
{
    auto* Game=GetWorld()->GetAuthGameMode<ARogueGameMode>();if(!Game||!Game->Hero)return;
    if(Stage>5){Game->EndRun(false);Game->ReturnToPreparation();Finish();return;}
    const auto Warnings=[&]
    {
        TArray<ARogueWarningSigil*> Result;
        for(TActorIterator<ARogueWarningSigil> It(GetWorld());It;++It)
            if(!It->IsActorBeingDestroyed()&&It->GetCaster()==Elite)Result.Add(*It);
        return Result;
    };
    const auto Step=[&](float Time)
    {
        Game->RunTime+=Time;Elite->Tick(Time);
        Elite->Sprite->SetComponentTickEnabled(false);Elite->Sprite->AdvanceAnimation(Time);
        AdvanceEffects(Time);
    };
    if(!bPrepared)
    {
        if(Stage==1)
        {
            StartFixture(Game,TEXT("FallenHoplite"));
            // This short, frozen first cast must not be photographed while a
            // newly imported editor material is still using a fallback shader.
            // Warm the real material before advancing any enemy cast clocks.
            auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/Environment/M_HostileWarning.M_HostileWarning"));
            Check(Material!=nullptr,TEXT("The actual hostile warning material loads before the first cast"));
            if(!Material){Finish();return;}
            Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
            Material->EnsureIsComplete();
            TArray<UObject*> Assets={Material};FAssetCompilingManager::Get().FinishCompilationForObjects(Assets);
            FlushRenderingCommands();
            const bool bReady=Material->IsComplete()&&!Material->IsCompiling();
            Check(bReady,TEXT("Hostile warning shaders are complete before any Fissure timing is advanced"));
            if(!bReady){Finish();return;}
            if(auto* Settings=GetWorld()->GetGameInstance()->GetSubsystem<URogueSettings>())Settings->SetCombatEffectsScale(0.f);
            Game->Hero->SetActorLocation(FVector(250,0,0));
            Elite=Enemy(Game,10,FVector(-120,0,0));
            Check(IsValid(Elite),TEXT("Fissure review spawns the actual Minotaur at normal gameplay scale"));
            if(!IsValid(Elite)){Finish();return;}
        }
        bPrepared=true;PreparedFrame=GFrameCounter;StageStarted=Elapsed;return;
    }
    if(GFrameCounter<=PreparedFrame+3||Elapsed-StageStarted<.3f)return;
    if(!bObserved)
    {
        if(Stage==1)
        {
            for(int32 I=0;I<600&&Elite->TelegraphRemaining<=0.f;++I)Step(1.f/60.f);
            Check(Elite->TelegraphRemaining>0.f,TEXT("Native special reservation starts the unchanged Fissure warning"));
            if(Elite->TelegraphRemaining<=0.f){Finish();return;}
            Step(Elite->TelegraphRemaining*.5f);
            const auto Marks=Warnings();Check(Marks.Num()==2,TEXT("Two captured rectangular warnings remain visible with combat effects off"));
            for(auto* Mark:Marks)
            {
                Check(Mark->Art->IsVisible()&&Mark->GetShape()==ERogueWarningShape::Lane&&
                    FMath::IsNearlyEqual(Mark->GetCastProgress(),.5f,.02f),TEXT("Half-cast fill follows the live warning clock"));
                auto* Material=Cast<UMaterialInstanceDynamic>(Mark->Art->GetMaterial(0));
                Check(Material&&Material->GetMaterial()&&Material->GetMaterial()->GetPathName()==TEXT("/Game/Art/Environment/M_HostileWarning.M_HostileWarning"),
                    TEXT("Live lane actually uses the imported hostile warning material"));
                if(!Material)continue;
                Material->EnsureIsComplete();
                Check(Material->IsComplete()&&!Material->IsCompiling(),TEXT("Live lane material is shader-ready for the warning capture"));
                FLinearColor Tint=FLinearColor::Transparent;float Progress=-1,Style=-1,Shape=-1,Length=-1,Width=-1;
                const bool bTint=Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Tint")),Tint);
                const bool bProgress=Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Progress")),Progress);
                const bool bStyle=Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("ActiveStyle")),Style);
                const bool bShape=Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("ShapeKind")),Shape);
                const bool bLength=Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HalfLength")),Length);
                const bool bWidth=Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("HalfWidth")),Width);
                Check(bTint&&Tint.Equals(FLinearColor(1.f,.28f,.07f,1.f),.001f),
                    FString::Printf(TEXT("Live warning MID retains its orange tint: %s"),*Tint.ToString()));
                Check(bProgress&&FMath::IsNearlyEqual(Progress,Mark->GetCastProgress(),.001f)&&bStyle&&Style==0.f,
                    FString::Printf(TEXT("Live warning MID uses half-cast fill and warning style: Progress=%.3f ActiveStyle=%.1f"),Progress,Style));
                Check(bShape&&Shape==float(ERogueWarningShape::Lane)&&bLength&&bWidth&&
                    FMath::IsNearlyEqual(Length,Mark->GetHalfLength())&&FMath::IsNearlyEqual(Width,Mark->GetHalfWidth()),
                    FString::Printf(TEXT("Live warning MID uses the actual rectangular damage extents: Shape=%.1f HalfLength=%.1f HalfWidth=%.1f"),Shape,Length,Width));
            }
            FlushRenderingCommands();
        }
        else if(Stage==2)
        {
            const FVector Lane=Elite->GetEliteLaneCenters()[0];Game->Hero->SetActorLocation(Lane);
            const float Health=Game->Hero->Health;Step(Elite->TelegraphRemaining+.001f);
            Check(Game->Hero->Health==Health,TEXT("Release does not invent an early damage tick"));
            Step(.01f);
            Check(Game->Hero->Health<Health,TEXT("First actual damage pulse strikes the captured lane"));
            for(auto* Mark:Warnings())Check(Mark->GetActiveStyle()==ERogueWarningActiveStyle::FissureLane&&Mark->GetActiveImpactStrength()==1.f&&Mark->Art->IsVisible(),
                TEXT("Actual first pulse creates a full essential impact flash"));
        }
        else if(Stage==3)
        {
            const float Health=Game->Hero->Health;Step(.22f);
            Check(Game->Hero->Health==Health,TEXT("Between pulses no extra damage is introduced"));
            for(auto* Mark:Warnings())Check(Mark->GetActiveImpactStrength()==0.f&&Mark->IsPointFilled(Mark->GetActorLocation())&&Mark->Art->IsVisible(),
                TEXT("The flash ends while the restrained live danger fill remains visible"));
            Game->Phase=ERoguePhase::Paused;const float Remaining=Elite->GetEliteActiveRemaining();Step(.5f);
            Check(Elite->GetEliteActiveRemaining()==Remaining,TEXT("Pause holds the real active interval and essential presentation"));Game->Phase=ERoguePhase::Playing;
        }
        else if(Stage==4)
        {
            const auto Centers=Elite->GetEliteLaneCenters();const FVector Gap=(Centers[0]+Centers[1])*.5f;
            // Clear only the fixture hero's previous hit immunity, so this gap
            // check demonstrates geometry rather than protection from that hit.
            Game->Hero->ResetForRun();Game->Hero->SetActorLocation(Gap);Game->Hero->SetActorTickEnabled(false);
            Game->Hero->Sprite->SetComponentTickEnabled(false);
            const float Health=Game->Hero->Health;Step(.29f);
            Check(Game->Hero->Health==Health,TEXT("An unprotected hero in the captured center gap avoids the next scheduled pulse"));
            for(auto* Mark:Warnings())Check(Mark->GetActiveImpactStrength()==1.f&&!Mark->ContainsPoint(Gap),TEXT("The next native pulse flashes both lanes without filling their safe gap"));
        }
        else if(Stage==5)
        {
            const float Health=Game->Hero->Health;Step(Elite->GetEliteActiveRemaining()+.001f);
            Check(Warnings().IsEmpty()&&Elite->GetEliteLaneCenters().IsEmpty()&&Elite->GetEliteRecoveryRemaining()>0.f,
                TEXT("Real expiry removes both danger footprints and opens unchanged recovery"));
            Check(Game->Hero->Health==Health,TEXT("Expiry has no delayed damage"));
        }
        bObserved=true;PreparedFrame=GFrameCounter;StageStarted=Elapsed;return;
    }
    static const TCHAR* Names[]={TEXT(""),TEXT("01-Fissure-Warning-FX0.png"),TEXT("02-Fissure-Impact-FX0.png"),
        TEXT("03-Fissure-Persistent-FX0.png"),TEXT("04-Fissure-NextPulse-SafeGap-FX0.png"),TEXT("05-Fissure-Expired-FX0.png")};
    if(Shot(Names[Stage]))Advance();
}
