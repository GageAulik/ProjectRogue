#include "RogueHUD.h"
#include "Engine/Texture2D.h"

void ARogueHUD::ChronicleMeter(float X,float Y,float W,float H,float Ratio,bool bHealth)
{
    if(!ChronicleMeters) return;
    const float Fraction=FMath::Clamp(Ratio,0.f,1.f);
    // Measured rectangles from the original 1536x1024 image. The full alpha
    // silhouette is retained. Endcaps scale uniformly with height; only the
    // straight central rails stretch, and fills crop to the remaining value.
    const FVector2D Origin=bHealth?FVector2D(18,162):FVector2D(785,193);
    const FVector2D Size=bHealth?FVector2D(739,151):FVector2D(739,103);
    const float Scale=H/Size.Y,SourceCap=bHealth?94.f:106.f;
    const float Cap=FMath::Min(W*.22f,SourceCap*Scale);
    auto Piece=[&](FVector2D UV,FVector2D Span,float PX,float PY,float PW,float PH)
    {
        if(PW<=0||PH<=0) return;
        DrawTexture(ChronicleMeters,UIOrigin.X+PX*UIScale,UIOrigin.Y+PY*UIScale,PW*UIScale,PH*UIScale,
            UV.X/1536.f,UV.Y/1024.f,Span.X/1536.f,Span.Y/1024.f,FLinearColor::White,BLEND_Translucent);
    };
    Piece(Origin,FVector2D(SourceCap,Size.Y),X,Y,Cap,H);
    Piece(Origin+FVector2D(SourceCap,0),FVector2D(Size.X-SourceCap*2,Size.Y),X+Cap,Y,W-Cap*2,H);
    Piece(Origin+FVector2D(Size.X-SourceCap,0),FVector2D(SourceCap,Size.Y),X+W-Cap,Y,Cap,H);
    const float InnerY=Y+(bHealth?52.f:23.f)*Scale;
    const float InnerH=(bHealth?61.f:60.f)*Scale;
    const float InnerX=X+Cap-2.f,InnerW=W-Cap*2+4.f;
    const FVector2D FillOrigin=bHealth?FVector2D(52,454):FVector2D(820,454);
    Piece(FillOrigin,FVector2D(665*Fraction,59),InnerX,InnerY,InnerW*Fraction,InnerH);
}
