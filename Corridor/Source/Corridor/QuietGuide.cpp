#include "QuietGuide.inl"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"

// All HUDs use the same real-time overlay, including paused edit frames.
void FQuietGuide::Draw(UCanvas* Canvas,UFont* Face,bool UpperRight) const
{
    const double Now=FPlatformTime::Seconds();
    if(!Canvas || !Face || !Visible(Now)) return;
    const float U=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    if(U<=0) return;
    const float Age=float(Now-Started);
    const float Alpha=FMath::Clamp(FMath::Min(Age/.12f,(float(Duration)-Age)/.35f),0.f,1.f);
    const FVector2D Position=UpperRight ? FVector2D(Canvas->SizeX-475*U,68*U)
                                        : FVector2D(61*U,Canvas->SizeY-149*U);
    FSlateFontInfo Font(Face,FMath::Max(9,FMath::RoundToInt(13*U)),TEXT("Medium"));
    FCanvasTextItem Item(Position,FText::FromString(Line),Font,FLinearColor(.86f,.97f,1.f,.98f*Alpha));
    Item.EnableShadow(FLinearColor(.001f,.006f,.028f,.94f*Alpha),FVector2D(1,1));
    Canvas->DrawItem(Item);
}
