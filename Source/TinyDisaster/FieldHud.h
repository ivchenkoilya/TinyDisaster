#pragma once
#include "GameFramework/HUD.h"
#include "Engine/Canvas.h"

// Small vector marks remain legible on both the rug and bright windows.
namespace Instinct
{
    struct FPen
    {
        AHUD& Hud;
        UCanvas* Canvas;
        float X,Y,S;
        void Dot(float A,float B,float Rx,float Ry,FLinearColor Color) const
        {
            Canvas->K2_DrawPolygon(nullptr,FVector2D(X+A*S,Y+B*S),FVector2D(Rx*S,Ry*S),32,Color);
        }
        void Line(float A,float B,float C,float D,FLinearColor Color,float Stroke=2.f) const
        {
            Hud.DrawLine(X+A*S,Y+B*S,X+C*S,Y+D*S,Color,Stroke*S);
        }
        void Arc(float Radius,float From,float To,FLinearColor Color,float Stroke) const
        {
            const int N=FMath::Max(1,FMath::CeilToInt(FMath::Abs(To-From)/8.f));
            float Last=From*UE_PI/180.f;
            for(int I=1;I<=N;++I)
            {
                const float Angle=FMath::Lerp(From,To,float(I)/N)*UE_PI/180.f;
                Line(Radius*FMath::Cos(Last),Radius*FMath::Sin(Last), Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),Color,Stroke);
                Last=Angle;
            }
        }
        void Heart(FLinearColor Color) const
        {
            Dot(-4,-3,5.8f,5.8f,Color);Dot(4,-3,5.8f,5.8f,Color);
            for(int I=0;I<10;++I)Line(-9+I,I,9-I,I,Color,1.75f);
            Line(-8,-1,-4,-1,FLinearColor::Black,1.15f);
            Line(-4,-1,-2,-4,FLinearColor::Black,1.15f);
            Line(-2,-4,1,3,FLinearColor::Black,1.15f);
            Line(1,3,3,-1,FLinearColor::Black,1.15f);
            Line(3,-1,8,-1,FLinearColor::Black,1.15f);
        }
        void Bolt(FLinearColor Color) const
        {
            Line(5,-10,-6,1,Color,3);
            Line(-6,1,5,-1,Color,3);
            Line(5,-1,-4,10,Color,3);
        }
        void Dial(int Minutes,FLinearColor Color,FLinearColor Shadow) const
        {
            Dot(0,0,15,15,Shadow);
            if(Minutes>=360&&Minutes<1200)
            {
                Dot(0,0,5,5,Color);
                for(int I=0;I<8;++I)
                {
                    const float T=UE_PI*I/4.f;
                    const float A=FMath::Cos(T),B=FMath::Sin(T);
                    Line(8*A,8*B,11*A,11*B,Color,1.8f);
                }
            }
            else{Dot(0,0,9,9,Color);Dot(4,-4,8.25f,8.25f,Shadow);}
        }
        void Track(bool Cat,float Attention,uint8 Stage,FLinearColor Color) const
        {
            const FLinearColor Base(.012f,.009f,.028f,.97f);
            const float Open=Stage==1||Stage==2?1.f:Attention;
            Dot(0,0,29,29,Base);
            // Paired arcs close in towards the target as attention increases.
            for(int I=0;I<2;++I)
            {
                const float A=I*180.f+8.f;
                Arc(25,A,A+164,FLinearColor(.30f,.30f,.46f,.62f),2.4f);
                Arc(25,A,A+164*Open,Color,3.2f);
            }
            if(Cat)
            {
                Dot(0,5,9.3f,6.3f,Color);
                Dot(0,2,6.7f,6.4f,Color);
                for(float Side:{-1.f,1.f})
                {
                    Dot(Side*4,-9.2f,3,4.3f,Color);
                    Dot(Side*11,-4,2.7f,3.8f,Color);
                }
            }
            else
            {
                const float A=3.f+Open*6.6f;
                for(int I=-7;I<7;++I)
                {
                    const float Left=I/7.f,Right=(I+1)/7.f;
                    for(float Side:{-1.f,1.f})
                        Line(Left*15,Side*A*(1-Left*Left),Right*15,Side*A*(1-Right*Right),Color,1.9f);
                }
                Dot(0,0,2.6f+4*Open,2.6f+4*Open,Color);
                Dot(1.5f,-1.6f,1.55f,1.55f,Base);
            }
            if(Stage==2)
            {
                const float T=Hud.GetWorld()->GetTimeSeconds()*12.f;
                const float R=34.f+2*FMath::Sin(T);
                for(int I=0;I<4;++I)Arc(R,90*I+12,90*I+78,Color,2.f);
            }
        }
    };
}
