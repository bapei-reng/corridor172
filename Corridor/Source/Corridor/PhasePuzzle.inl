// Transfer coordinates are centimetres on a plane 6 m from the design eye.
// Parallax is measured from the live eye, never by testing a trigger volume.
struct FPhasePuzzle
{
    int Number=0;
    APlayerController* PC=nullptr;
    UProceduralMeshComponent *Fixed=nullptr,*Moving=nullptr;
    AActor* Gate=nullptr;
    AActor* Spans[3]={};
    FVector Eye,N,Right,Down;
    Poly Start,Goal,Pose,Shown;
    TArray<Poly> Masks;
    TArray<double> Depths;
    TArray<FVector> Ends;
    bool Solved=false,Complete=false,Valid=false,Ready=false,Selected=false,Transition=false;
    float Progress=0;
    int Match=0,Score=0;
    double Gap=0;
    V Error=V::ZeroVector;
    FString Hint;
    const FColor Cyan{45,220,246}, Amber{255,167,50}, Dark{24,36,51}, Silver{138,164,180};
    FVector World(V Q,double D=600.) const
    {
        return Eye+(N*600.+Right*Q.X+Down*Q.Y)*(D/600.);
    }
    V Flatten(FVector Origin,FVector Ray) const
    {
        const double Den=Ray|N;
        if(Den<.001) return V(1.e5,1.e5);
        const FVector D=Origin-Eye+Ray*((600.-((Origin-Eye)|N))/Den);
        return V(D|Right,D|Down);
    }
    V Design(FVector P) const {return Flatten(Eye,P-Eye);}
    static constexpr int AperturePassPercent=80;
    double ViewTolerance() const {return Number==1?14.:11.;}
    V Axis() const {return V(74,0);}
    static V Middle(const Poly& Points)
    {
        V P(0,0);
        for(V A:Points) P+=A;
        return P/Points.Num();
    }
    static Poly Circle(V C,double Radius,int Count=24)
    {
        Poly P;
        for(int I=0;I<Count;++I) P.Add(C+V(Radius,0).GetRotated(360.*I/Count));
        return P;
    }
    static Poly Bar(V A,V B,double W)
    {
        V D=(B-A).GetSafeNormal();
        V R=V(-D.Y,D.X)*W*.5;
        return {A+R,B+R,B-R,A-R};
    }
    void Fill(FTriangles& T,const Poly& P,FColor Tint,double D=600.) const
    {
        const FColor C=VentPattern::MeshColor(Tint);
        for(int I=2;I<P.Num();++I) T.Tri(World(P[0],D),World(P[I-1],D),World(P[I],D),C);
    }
    void Outline(FTriangles& T,const Poly& P,double Width,FColor C,double Depth) const
    {
        V A=P.Last();
        for(V B:P){Fill(T,Bar(A,B,Width),C,Depth); A=B;}
    }
    void Init(APlayerController* Owner,UMaterialInterface* Ink,int Id)
    {
        PC=Owner;Number=Id;
        Eye=FVector(300,0,Id==3?395:162);
        const FRotationMatrix Axes(FRotator(Id==3?-24:0,0,0));
        N=Axes.GetUnitAxis(EAxis::X); Right=Axes.GetUnitAxis(EAxis::Y); Down=-Axes.GetUnitAxis(EAxis::Z);
        AActor* Root=PC->GetWorld()->SpawnActor<AActor>();
        Fixed=Layer(Root,Ink);Moving=Layer(Root,Ink);
        for(TActorIterator<AActor> It(PC->GetWorld());It;++It)
        {
            if(It->ActorHasTag(TEXT("PhaseGate"))) Gate=*It;
            for(int I=0;I<3;++I) if(It->ActorHasTag(FName(*FString::Printf(TEXT("Span%d"),I)))) Spans[I]=*It;
        }
        FTriangles Art;
        V Park(283,0);
        if(Id==1)
        {
            // A luminous substrate is occluded by two banks of louvres.
            // Only the unpainted aperture remains visible in a correct assembly.
            const double X=45;
            auto Mask=[&](Poly P,double D)
            {
                Masks.Add(P);Depths.Add(D);
                Fill(Art,P,Dark,D);
            };
            Fill(Art,Box(V(-83,-128),V(173,124)),FColor(179,249,255),777);
            auto Radius=[](double Y){return FMath::Sqrt(FMath::Max(0.,54.*54.-FMath::Square(Y+52.)));};
            Mask(Box(V(-85,-130),V(175,-106)),490);
            for(int I=0;I<28;++I)
            {
                double A=-106+I*3.75,B=A+3.75;
                double U=Radius(A),W=Radius(B);
                Mask({{-85,A},{X-U,A},{X-W,B},{-85,B}},490);
                Mask({{X+U,A},{175,A},{175,B},{X+W,B}},704);
            }
            Mask(Box(V(-85,-1),V(27,101)),490);
            Mask(Box(V(-85,101),V(175,126)),704);
            Goal={{63,-1},{175,-1},{175,101},{63,101},{63,84},{84,84},{84,69},{63,69},{63,48},{107,48},{107,27},{63,27}};
            for(double D:{490.,704.})
            {
                const double U=D<500?-78:168;
                Fill(Art,Bar(V(U,-94),V(U,D<500?92:-8),2),Silver,D-1);
            }
            // Witness marks coincide only from the correct line of sight.
            for(V Q:{V(45,-114),V(-57,112)})
            {
                Outline(Art,Circle(Q,9),2,Cyan,480);
                Fill(Art,Circle(Q,4),Amber,692);
            }
            Outline(Art,Goal,1.6,Cyan,595);
            Park=V(285,15);
        }
        else if(Id==2)
        {
            Goal={{-86,-52},{13,-20},{-42,72}};
            Park=V(241,0);
            for(int I=0;I<3;++I)
            {
                V P=Goal[I],Q(-127,P.Y);
                Fill(Art,Bar(Q,P,3),Silver,615);
                Outline(Art,Circle(P,15),2,Cyan,608);
                Outline(Art,Circle(P,10,I+3),2,Cyan,607);
            }
            Outline(Art,Circle(Axis(),13),2,Silver,606);
            for(V D:{V(20,0),V(0,20)}) Fill(Art,Bar(Axis()-D,Axis()+D,2),Silver,605);
        }
        else
        {
            check(Spans[0] && Spans[1] && Spans[2]);
            Spans[2]->SetActorHiddenInGame(true);
            // The far segment has a single keyed edge, visible from the approach.
            Ends={{1000,-135,0},{1740,-135,0},{1740,135,0},{1470,135,0},{1470,83,0},{1330,83,0},{1330,135,0},{1000,135,0}};
            for(FVector Q:Ends) Goal.Add(Design(Q));
            Park=V(279,-36);
            Outline(Art,Goal,2.5,Cyan,604);
            for(int I=0;I<2;++I)
            {
                const double K=I==0?.82:1.1;
                for(int Side:{-1,1})
                {
                    V A=Design(FVector(600+200*I,Side*131,0)),B=Design(FVector(800+200*I,Side*131,0));
                    auto Point=[&](V Q){
                        FVector R=World(Q)-Eye;
                        return Eye+R*(-Eye.Z*K/R.Z)+FVector(0,0,.8);
                    };
                    Poly P=Bar(A,B,4);
                    for(int J=2;J<4;++J) Art.Tri(Point(P[0]),Point(P[J-1]),Point(P[J]),VentPattern::MeshColor(Cyan));
                }
            }
        }
        Art.Upload(Fixed);
        const V C=Middle(Goal);
        for(V P:Goal) Start.Add(Park+V(C.Y-P.Y,C.X-P.X));
        Pose=Start;
        Display(Pose);
    }
    void Display(const Poly& Q)
    {
        Shown=Q;
        FTriangles Art;
        const FColor Edge=Solved?Cyan:Amber;
        if(Number==2)
        {
            V Hub=Middle(Q);
            for(int I=0;I<3;++I)
            {
                Fill(Art,Bar(Hub,Q[I],15),Dark);
                Fill(Art,Bar(Hub,Q[I],4),Edge,599);
                Fill(Art,Circle(Q[I],11),Dark,598);
                Outline(Art,Circle(Q[I],9,I+3),3,Edge,597);
            }
            Fill(Art,Circle(Hub,8),Edge,596);
        }
        else
        {
            // Both silhouettes are unions of convex strips; never fill a notch.
            auto Quad=[&](V A,V B,V C,V D){ Fill(Art,{A,B,C,D},FColor(48,66,83)); };
            if(Number==1)
            {
                auto At=[&](int I){return Q[1]+Q[I]-Q[0];};
                Quad(Q[0],Q[1],At(11),Q[11]);
                Quad(Q[10],At(11),At(8),Q[9]);
                Quad(Q[8],At(8),At(7),Q[7]);
                Quad(Q[6],At(7),At(4),Q[5]);
                Quad(Q[4],At(4),Q[2],Q[3]);
            }
            else
            {
                Quad(Q[0],Q[1],Q[4],Q[5]);
                Quad(Q[0],Q[5],Q[6],Q[7]);
                Quad(Q[1],Q[2],Q[3],Q[4]);
            }
            Outline(Art,Q,3,Edge,599.);
            for(int I:{0,1,2}) Fill(Art,Circle(FMath::Lerp(Q[I],Middle(Q),.13),3),Silver,598.);
        }
        Art.Upload(Moving);
    }
    // Project the actual fixed silhouettes back to the reference plane.
    // The aperture score uses the background left after all masks are applied.
    static bool Contains(const Poly& P,V Q)
    {
        bool In=false;
        V A=P.Last();
        for(V B:P)
        {
            if((A.Y>Q.Y)!=(B.Y>Q.Y) && Q.X<(B.X-A.X)*(Q.Y-A.Y)/(B.Y-A.Y)+A.X) In=!In;
            A=B;
        }
        return In;
    }
    double Aperture(FVector From,const Poly& Piece) const
    {
        TArray<Poly> View=Masks;
        for(int I=0;I<View.Num();++I) for(V& Q:View[I])
            Q=Flatten(From,World(Q,Depths[I])-From);
        // Scan each row once, accumulating the intervals covered by plates.
        int Shared=0,Either=0;
        for(double Y=-120.5;Y<122;Y+=4)
        {
            bool Covered[64]={};
            for(const Poly& Mask:View)
            {
                double Lo=1.e8,Hi=-1.e8;
                V A=Mask.Last();
                for(V B:Mask)
                {
                    if((A.Y>Y)!=(B.Y>Y))
                    {
                        double X=A.X+(B.X-A.X)*(Y-A.Y)/(B.Y-A.Y);
                        Lo=FMath::Min(Lo,X);Hi=FMath::Max(Hi,X);
                    }
                    A=B;
                }
                for(int I=0;I<64;++I) if(-80.5+I*4>=Lo && -80.5+I*4<Hi) Covered[I]=true;
            }
            for(int I=0;I<64;++I)
            {
                V P(-80.5+I*4,Y);
                const bool Lit=!Covered[I] && !Contains(Piece,P);
                const double X=P.X-45;
                const bool Aim=(Y<-1 && X*X+(Y+52)*(Y+52)<54*54) ||
                    (Y>=-1 && Y<101 && X>=-18 && X<(Y>=27 && Y<48?62:Y>=69 && Y<84?39:18));
                Shared+=Lit && Aim; Either+=Lit || Aim;
            }
        }
        return double(Shared)/FMath::Max(1,Either);
    }
    void Measure(FVector From,const Poly& Current)
    {
        Gap=0;Match=0;Ready=false;
        auto MeasureAt=[&](V Q,double A,double B)
        {
            auto See=[&](double D){return Flatten(From,World(Q,D)-From);};
            double G=(See(A)-See(B)).Size();
            if(G>Gap){Gap=G;Error=Q;}
        };
        if(Number==1) for(V Q:{V(45,-114),V(-57,112)}) MeasureAt(Q,480,692);
        if(Number==3) for(double Y:{-135.,135.})
        {
            FVector Delta=FVector(800,Y,0)-Eye;
            MeasureAt(Design(Eye+Delta),(Delta|N)*.82,(Delta|N)*1.1);
            Delta=FVector(1000,Y,0)-Eye;
            MeasureAt(Design(Eye+Delta),(Delta|N)*1.1,600);
        }
        double Worst=0;
        for(int I=0;I<Goal.Num();++I)
        {
            const double D=(Current[I]-Goal[I]).Size();
            if(D<=8) ++Match;
            if(D>Worst){Worst=D;if(Gap<=ViewTolerance()) Error=Goal[I];}
        }
        if(Number==1)
        {
            // Vertex distances only locate the guide marker in the aperture puzzle.
            // Truncate so a displayed 80% always clears the silhouette threshold.
            Score=FMath::FloorToInt(100.*Aperture(From,Current));
            Ready=Gap<=ViewTolerance() && Score>=AperturePassPercent;
            return;
        }
        Score=FMath::RoundToInt(100.*double(Match)/Goal.Num());
        Ready=Gap<=ViewTolerance() && Worst<=8.;
    }
    void Preview(const FView& Cam,const FEdit& E)
    {
        if(Solved) return;
        Selected=E.Valid();
        Valid=false;
        auto InFrame=[&](V P){
            FVector A=World(P);
            V Q=Cam.Project(A);
            return Cam.Depth(A)>5 && Q.X>=0 && Q.Y>=0 && Q.X<Cam.Size.X && Q.Y<Cam.Size.Y;
        };
        for(V P:Pose) if(!InFrame(P) || !E.Contains(Cam.Project(World(P)))) Selected=false;
        Poly Candidate=Pose;
        if(Selected)
        {
            Valid=true;
            for(V& Q:Candidate)
            {
                const V Pixel=E.Apply(Cam.Project(World(Q)));
                Q=Flatten(Cam.Eye,Cam.Ray(Pixel));
                if(FMath::Abs(Q.X)>510 || FMath::Abs(Q.Y)>335) Valid=false;
            }
            if(!Valid) Candidate=Pose;
        }
        if(Shown!=Candidate) Display(Candidate);
        Measure(Cam.Eye,Candidate);
        Ready&=Valid;
        for(V P:Goal) Ready&=InFrame(P);
        if(Number==2) Ready&=E.Actions==7;
    }
    void Commit(const FView& Cam,const FEdit& E,bool Apply,FClock& Timer)
    {
        if(Solved) return;
        Preview(Cam,E);
        if(Apply && Ready)
        {
            Solved=true; Timer={};Pose=Goal;Display(Pose);
            UE_LOG(LogTemp,Display,TEXT("Phase %d solved score=%d gap=%.2f"),Number,Score,Gap);
        }
        else
        {
            if(Apply && Valid && Number!=2)
            {
                Pose=Shown;Timer={Timer.Scale*E.Scale,Lifetime};
            }
            if(Apply) Hint=!Selected?TEXT("请完整框选琥珀色部件"):!Valid?TEXT("超出可编辑区域"):
                Number==2?TEXT("触点未全部接通，电路已复位"):TEXT("尚未接通，可再次编辑");
            Display(Pose);
        }
    }
    void Advance(float Dt,FClock& Timer)
    {
        auto* Ch=PC->GetCharacter();
        if(!Ch || Transition) return;
        FVector At=Ch->GetActorLocation();
        if(!Solved)
        {
            if(Timer.Seconds>0 && (Timer.Seconds-=Dt)<=0)
            {
                Pose=Start;Timer={};Display(Pose);Hint=TEXT("部件已复原");
            }
            Measure(PC->PlayerCameraManager->GetCameraLocation(),Pose);
        }
        if(Number==3 && At.Z<95.)
        {
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(FVector(314,0,333),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(-24,0,0));
            return;
        }
        if(!Solved) return;
        if(Progress<1)
        {
            Progress=FMath::Min(1.f,Progress+Dt/(Number==3?1.65f:1.1f));
            const double T=FMath::SmoothStep(0.,1.,double(Progress));
            if(Gate) Gate->SetActorLocation(FVector(1160,-390,125+258*T));
            if(Number==3)
            {
                Fixed->SetVisibility(false);
                Spans[2]->SetActorHiddenInGame(false);
                FTriangles Lane;
                const FColor Line=VentPattern::MeshColor(Cyan);
                for(int I=0;I<3;++I)
                {
                    const double K=I==0?.82:I==1?1.1:1.;
                    const double L=I==2?740:200;
                    const double X=I==0?700:I==1?900:1370;
                    FVector Begin(300+(X-300)*K,0,395*(1-K)-12);
                    Spans[I]->SetActorLocation(FMath::Lerp(Begin,FVector(I==0?605.:X,0,221),T));
                    Spans[I]->SetActorScale3D(FVector(FMath::Lerp(L*K,I==0?390.:L,T)/100.,2.7*FMath::Lerp(K,1.,T),.24));
                    const FVector Center=Spans[I]->GetActorLocation()+FVector(0,0,12.5);
                    const FVector Extent=Spans[I]->GetActorScale3D()*50.;
                    for(int Side:{-1,1})
                    {
                        FVector B=Center+FVector(1-Extent.X,Side*(Extent.Y-6),0);
                        FVector U(2*Extent.X-2,0,0),Vt(0,3,0);
                        Lane.Tri(B,B+U,B+U+Vt,Line);
                        Lane.Tri(B,B+U+Vt,B+Vt,Line);
                    }
                    if(Progress>=1)
                    {
                        auto* Part=Spans[I]->FindComponentByClass<UStaticMeshComponent>();
                        Part->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                        Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                        Spans[I]->SetActorEnableCollision(true);
                    }
                }
                Lane.Upload(Moving);
            }
        }
        if(Number==3)
        {
            if(Progress>=1 && At.X>1880) Complete=true;
            if(Complete && At.X>2180 && FMath::Abs(At.Y)<122)
            {
                Transition=true;
                const bool Bot=UGameplayStatics::HasOption(PC->GetWorld()->GetAuthGameMode()->OptionsString,TEXT("Follower"));
                UGameplayStatics::OpenLevel(PC,TEXT("/Game/Maps/L_DualProjection"),true,Bot?TEXT("Follower"):TEXT(""));
            }
            return;
        }
        if(At.X>1200.)
        {
            Transition=true;
            const bool Bot=UGameplayStatics::HasOption(PC->GetWorld()->GetAuthGameMode()->OptionsString,TEXT("Follower"));
            UGameplayStatics::OpenLevel(PC,Number==1?TEXT("/Game/Maps/L_Sequence"):TEXT("/Game/Maps/L_ImpossibleBridge"),true,Bot?TEXT("Follower"):TEXT(""));
        }
    }
};

