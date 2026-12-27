// The design plane is 10 m in front of each intended viewing point.
// Each fragment is a homothetic copy at its own physical depth.
struct FHangingPattern
{
    FString Name;
    FVector Eye;
    TArray<Poly> Parts;
    TArray<double> Distances;
    UProceduralMeshComponent* Model=nullptr;
    UStaticMeshComponent* Wreck=nullptr;
    bool Taken=false;
    double Score=0,Gap=0,Drop=0;
    V BreakAt=V::ZeroVector;
    FVector World(int I,V P) const
    {
        return Eye+FVector(1000,P.X,P.Y+195)*(Distances[I]/1000.);
    }
    void Build(AActor* Owner,UMaterialInterface* Ink)
    {
        Model=Layer(Owner,Ink);
        FRelief Art;
        for(int I=0;I<Parts.Num();++I)
        {
            Poly Face;
            FVector Top=FVector::ZeroVector;
            for(V P:Parts[I])
            {
                FVector A=World(I,P);
                Face.Add(V(A.Y,A.Z));
                if(A.Z>Top.Z) Top=A;
            }
            double Sum=0; int N=0;
            for(V P:Face) if(P.Y==Top.Z){Sum+=P.X;++N;}
            Top.Y=Sum/N;
            Top.X+=4;
            const double Scale=Distances[I]/1000.;
            const FVector Up(0,0,Scale);
            const FVector Join=Top+Up*27;
            Art.Cable(Join,FVector(Top.X,Top.Y,1000),1.4);
            for(double Side:{-1.,1.})
                Art.Cable(Top+FVector(0,Side*3*Scale,0),Join,1.25*Scale);
            Art.Cable(Top,Top+Up*7,4.8*Scale);
            Art.Cable(Join-Up*4,Join+Up*5,3.6*Scale);
            Art.Cable(Join+Up*5,Join+Up*8,2.6*Scale);
            Art.Plate(Face,Top.X-4,8,FColor(194,203,200),FColor(31,41,49));
            // Build each inset in the original facet fan so the cut edges stay fixed.
            V Center(0,0);
            for(V P:Face) Center+=P;
            Center/=Face.Num();
            const FColor Signal(105,235,243),Shadow(21,32,42),Steel(149,164,170);
            double Clearance=1000.;
            for(int J=0;J<Face.Num();++J)
            {
                V A=Face[J],B=Face[(J+1)%Face.Num()];
                auto At=[&](V P,double T){
                    V Q=FMath::Lerp(P,Center,T);
                    return FVector(Top.X-5.35-1.8*T,Q.X,Q.Y);
                };
                V Edge=B-A;
                double Along=FMath::Clamp(((Center-A)|Edge)/Edge.SizeSquared(),0.,1.);
                Clearance=FMath::Min(Clearance,(Center-A-Edge*Along).Size());
                auto Strip=[&](double Start,double End,double Outer,double Inner,FColor Color)
                {
                    V L=FMath::Lerp(A,B,Start),R=FMath::Lerp(A,B,End);
                    FColor Tint=VentPattern::MeshColor(Color);
                    Art.Mesh.Tri(At(L,Outer),At(R,Outer),At(R,Inner),Tint);
                    Art.Mesh.Tri(At(R,Inner),At(L,Inner),At(L,Outer),Tint);
                };
                bool Lit=A.Y+B.Y>2*Center.Y;
                Strip(.0,1.,.10,.14,Lit?Steel:FColor(80,98,107));
                Strip(.08,.92,.17,.225,Signal);
                Strip(.0,1.,.26,.32,Lit?FColor(181,188,182):FColor(91,109,116));
                Strip(.0,1.,.32,.76,Lit?FColor(99,126,136):FColor(71,93,104));
                Strip(.0,1.,.76,1.,FColor(53,71,81));
                if(Edge.Size()>70*Scale)
                    for(int K=0;K<3;++K)
                        Strip(.08+K*.06,.11+K*.06,.23,.255,FColor(244,162,60));
            }
            // Recessed hex socket, steel collar and illuminated locking pin.
            double Radius=FMath::Min(Clearance*.58,14.*Scale);
            auto Nut=[&](double Size,double Depth,FColor Tint)
            {
                Poly Ring;
                for(int K=0;K<6;++K)
                {
                    double Angle=K*UE_DOUBLE_PI/3.;
                    Ring.Add(Center+V(FMath::Cos(Angle),FMath::Sin(Angle))*Radius*Size);
                }
                Art.Plate(Ring,Top.X-Depth,1.,Steel,Tint);
            };
            if(Radius>1.)
            {
                Nut(1.,7.6,Shadow);
                Nut(.76,8.2,Steel);
                Nut(.56,8.8,Shadow);
                Nut(.32,9.4,Signal);
            }
        }
        Art.Mesh.Upload(Model);
    }
    // Symmetric sampled Chamfer distance to polygon edges, including the
    // cut edges. A separate shared-vertex graph rejects disconnected seams.
    static double Chamfer(const Poly& A,const Poly& B)
    {
        double Sum=0;
        for(int I=0;I<A.Num();++I) for(int K=0;K<5;++K)
        {
            V P=FMath::Lerp(A[I],A[(I+1)%A.Num()],K*.2);
            double Best=DBL_MAX;
            for(int J=0;J<B.Num();++J)
            {
                V D=B[(J+1)%B.Num()]-B[J];
                Best=FMath::Min(Best,(P-B[J]-D*FMath::Clamp(((P-B[J])|D)/D.SizeSquared(),0.,1.)).SizeSquared());
            }
            Sum+=FMath::Sqrt(Best);
        }
        return Sum/(A.Num()*5);
    }
    bool Measure(APlayerController* PC,const FView& Cam)
    {
        Score=Gap=0;
        if(Taken || Cam.Eye.X>=Eye.X+Distances[0]-30) return false;
        TArray<Poly> Observed;
        TArray<Poly> Screen;
        V Offset(0,0);
        int Count=0;
        for(int I=0;I<Parts.Num();++I)
        {
            Poly& Image=Observed.AddDefaulted_GetRef();
            Poly& Pixels=Screen.AddDefaulted_GetRef();
            FVector Center=FVector::ZeroVector;
            for(V P:Parts[I])
            {
                FVector W=World(I,P);
                V Q=Cam.Project(W);
                if(Cam.Depth(W)<5 || Q.X<0 || Q.Y<0 || Q.X>Cam.Size.X || Q.Y>Cam.Size.Y) return false;
                Pixels.Add(Q);
                FVector Ray=Cam.Ray(Q);
                if(Ray.X<.12) return false;
                FVector Hit=Cam.Eye+Ray*((Eye.X+1000-Cam.Eye.X)/Ray.X)-Eye;
                V Flat(Hit.Y,Hit.Z-195);
                Image.Add(Flat);Offset+=Flat-P;++Count;
                Center+=W;
            }
            FCollisionQueryParams Params(SCENE_QUERY_STAT(HangingView),false,PC->GetPawn());
            if(PC->GetWorld()->LineTraceTestByChannel(Cam.Eye,Center/Parts[I].Num(),ECC_Visibility,Params)) return false;
        }
        double Error=0;
        for(int I=0;I<Parts.Num();++I)
        {
            for(V& P:Observed[I]) P-=Offset/Count;
            Error+=Chamfer(Observed[I],Parts[I])+Chamfer(Parts[I],Observed[I]);
            for(int J=0;J<I;++J) for(int K=0;K<Parts[I].Num();++K)
            {
                int L=Parts[J].IndexOfByKey(Parts[I][K]);
                if(L==INDEX_NONE) continue;
                double G=(Observed[I][K]-Observed[J][L]).Size();
                if(G>Gap){Gap=G;BreakAt=(Screen[I][K]+Screen[J][L])*.5;}
            }
        }
        Error/=2*Parts.Num();
        Score=100./(1.+(Error+Gap*.28)/48.);
        return Gap<=15 && Error<=6;
    }
};

struct FHallStage
{
    FQuietGuide& Guide;
    explicit FHallStage(FQuietGuide& InGuide) : Guide(InGuide) {}
    struct FBlock
    {
        AActor* Body;
        FVector Foot;
        double Size;
        FClock Timer;
        void Resize(double Factor)
        {
            double D=Size*Factor;
            Body->SetActorTransform(FTransform(FQuat::Identity,Foot+FVector(0,0,D*.5),FVector(D*.01)));
        }
    };
    APlayerController* PC=nullptr;
    AActor* Gate=nullptr;
    TArray<AActor*> Panels;
    TArray<FBlock> Blocks;
    TArray<FHangingPattern> Groups;
    UProceduralMeshComponent *Seal=nullptr,*Volley=nullptr;
    UPointLightComponent* VolleyLight=nullptr;
    UStaticMeshComponent *Shield=nullptr,*Hammer=nullptr,*Bot=nullptr;
    bool Guard=false,Armed=false,Locked=false,Blocking=false,Broken=false,Companion=false;
    double RoadX() const {return Guard?0.:2400.;}
    bool OnRoad() const
    {
        return Guard || (PC->GetPawn() && PC->GetPawn()->GetActorLocation().X>=RoadX());
    }
    int Best=-1;
    double Raise=0,Swing=0,Flight=-1,Delay=.8,Elapsed=0,Shatter=0,Notice=0;
    FString Status;
    void Say(FString Value){Status=Value;Notice=2.;}
    static Poly Rect(double X,double Y,double W,double H)
    {
        return {{X,Y},{X+W,Y},{X+W,Y+H},{X,Y+H}};
    }
    void Init(APlayerController* Controller,UMaterialInterface* Ink,bool Defense)
    {
        PC=Controller;Guard=Defense;
        auto* World=PC->GetWorld();
        for(TActorIterator<AActor> It(World);It;++It)
        {
            AActor* A=*It;
            if(A->ActorHasTag(TEXT("HallExit"))) Gate=A;
            if(A->ActorHasTag(TEXT("BreakDoor"))) Panels.Add(A);
            if(A->ActorHasTag(TEXT("HallBlock")))
            {
                double Size=A->GetActorScale3D().X*100.;
                Blocks.Add({A,A->GetActorLocation()-FVector(0,0,Size*.5),Size,{}});
            }
        }
        AActor* Visuals=World->SpawnActor<AActor>();
        auto Add=[&](const TCHAR* Name,double Y,TArray<Poly> Shape,TArray<double> Depth,double Z=160.)
        {
            FHangingPattern& G=Groups.AddDefaulted_GetRef();
            G.Name=Name;G.Eye=FVector(520,Y,Z);
            G.Parts=MoveTemp(Shape);G.Distances=MoveTemp(Depth);
            if(!Guard) G.Build(Visuals,Ink);
        };
        Add(TEXT("盾牌"),-145,{
            {{-120,80},{0,138},{120,80},{120,32},{-120,32}},
            {{-120,32},{0,32},{0,-147},{-88,-68}},
            {{0,32},{120,32},{88,-68},{0,-147}}},{600,1030,1440});
        Add(TEXT("战锤"),160,{
            {{-126,119},{-109,137},{109,137},{126,119},{126,50},{109,32},{18,32},{-18,32},{-109,32},{-126,50}},
            Rect(-18,-146,36,178)},{625,1400});
        Add(TEXT("锈蚀扳手"),509,{
            {{-78,132},{-32,88},{32,88},{78,132},{84,52},{20,0},{-20,0},{-84,52}},
            {{-20,0},{20,0},{20,-109},{35,-140},{-35,-140},{-20,-109}}},{690,1320});
        Add(TEXT("故障机体"),-420,{
            {{-72,52},{-72,115},{-40,139},{68,125},{68,52},{26,52},{-26,52}},
            {{-26,52},{26,52},{87,3},{49,-80},{-40,-80},{-87,12}},
            {{-40,-80},{49,-80},{70,-141},{-65,-116}}},{650,987,1380});
        Add(TEXT("伴随机器人"),-680,{
            {{-69,55},{-69,116},{-47,138},{47,138},{69,116},{69,55},{40,55},{-40,55}},
            {{-40,55},{40,55},{70,28},{70,-51},{0,-115},{-70,-51},{-70,28}},
            Rect(-111,-51,41,79),Rect(70,-51,41,79)},{610,1260,920,1470},430.);
        auto Gear=[&](const TCHAR* Key)
        {
            auto* Part=NewObject<UStaticMeshComponent>(Visuals);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCastShadow(false);
            const FString Path=FString::Printf(TEXT("/Game/Lab/Gear/SM_%s/StaticMeshes/SM_%s.SM_%s"),Key,Key,Key);
            auto* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
            ensureAlwaysMsgf(Asset,TEXT("Missing equipment %s"),*Path);
            Part->SetStaticMesh(Asset);
            Part->RegisterComponent();
            return Part;
        };
        Shield=Gear(TEXT("Shield"));
        Hammer=Gear(TEXT("Hammer"));
        Bot=Gear(TEXT("Drone"));
        if(!Guard)
        {
            Groups[2].Wreck=Gear(TEXT("RustWrench"));
            Groups[3].Wreck=Gear(TEXT("BrokenBot"));
            for(int I:{2,3})
            {
                Groups[I].Wreck->SetVisibility(false);
                Groups[I].Wreck->SetCastShadow(true);
            }
        }
        Volley=Layer(Visuals,Ink);
        Armed=Guard;
        Companion=Guard && World->GetAuthGameMode() && UGameplayStatics::HasOption(World->GetAuthGameMode()->OptionsString,TEXT("Follower"));
        if(!Panels.IsEmpty())
        {
            Seal=Layer(Visuals,Ink);
            FRelief Lock;
            for(double Y:{-78.,59.})
                Lock.Plate(Rect(Y,0,19,240),389,3,FColor(105,124,137),FColor(61,77,90));
            for(double Z:{22.,182.}) Lock.Plate(Rect(-77,Z,154,14),387,4,FColor(117,133,141),FColor(58,73,85));
            Lock.Plate({{-40,119},{0,159},{40,119},{0,79}},386,4,FColor(191,205,216),FColor(47,59,69));
            Lock.Plate(Rect(-19,125,38,10),383,2,FColor::White,FColor(254,179,64));
            Lock.Plate(Rect(-3,101,6,24),383,2,FColor::White,FColor(254,179,64));
            Lock.Mesh.Upload(Seal);
            Seal->SetWorldLocation(FVector(RoadX(),0,0));
            FTriangles Rays;
            // Bloom is disabled in this project. Interpolate linear vertex
            // colours across the shell to retain a soft falloff at close range.
            const FColor Core=VentPattern::MeshColor(FColor(255,255,250));
            const FColor Gold=VentPattern::MeshColor(FColor(255,211,105));
            const FColor Ember=VentPattern::MeshColor(FColor(255,79,24));
            const FColor Rust=VentPattern::MeshColor(FColor(148,39,22));
            auto Strip=[&](FVector A,FVector B,FVector C,FVector D,FColor NearTint,FColor FarTint)
            {
                Rays.Tri(A,B,C,NearTint);
                Rays.Colors.Last()=FarTint;
                Rays.Tri(C,D,A,FarTint);
                Rays.Colors.Last()=NearTint;
            };
            for(double X:{-105.,-35.,35.,105.})
                for(double Z:{-60.,0.,60.,120.})
                {
                    // Local +X trails the wave as it moves toward world +Y.
                    auto Ring=[&](int K,double D,double R){
                        double T=K*2.*UE_DOUBLE_PI/24.+X*.021+Z*.013;
                        return FVector(D,X+R*FMath::Cos(T),Z+R*FMath::Sin(T));
                    };
                    for(int K=0;K<24;++K)
                    {
                        auto Band=[&](double D0,double R0,double D1,double R1,FColor Start,FColor End){
                            Strip(Ring(K,D0,R0),Ring(K+1,D0,R0),Ring(K+1,D1,R1),Ring(K,D1,R1),Start,End);
                        };
                        Rays.Tri(Ring(K,-8,3.8),Ring(K+1,-8,3.8),FVector(-10,X,Z),Core);
                        Band(-8,3.8,-5,6.,Core,Gold);
                        Band(-5,6.,0,8.,Gold,Ember);
                        Band(0,8.,8,4.,Ember,Gold);
                        Band(8,4.,61,1.,Gold,Rust);
                        if(K%8<6) Band(1,10.,1,11.3,Gold,Ember);
                        if(K%8<3) Band(6,13.,6,13.7,Ember,Rust);
                        if(K%6==0)
                        {
                            // Thin spiral filaments break up the silhouette
                            // without filling the gaps between the shots.
                            const double End=86.+18.*FMath::Sin(X+Z+K);
                            Strip(Ring(K,4,7.),Ring(K+1,4,7.),Ring(K+3,32,6.),Ring(K+2,32,6.),Core,Gold);
                            Rays.Tri(Ring(K+2,32,6.),Ring(K+3,32,6.),Ring(K+4,End,2.),Gold);
                            Rays.Colors.Last()=Ember;
                        }
                    }
                }
            Rays.Upload(Volley);
            Volley->SetVisibility(false);
            VolleyLight=NewObject<UPointLightComponent>(Visuals);
            VolleyLight->SetMobility(EComponentMobility::Movable);
            VolleyLight->SetCastShadows(false);
            VolleyLight->SetAttenuationRadius(320.f);
            VolleyLight->bUseInverseSquaredFalloff=false;
            VolleyLight->SetLightColor(FLinearColor(1.f,.22f,.035f));
            VolleyLight->SetIntensity(0.f);
            VolleyLight->RegisterComponent();
        }
        Shield->SetVisibility(false);Hammer->SetVisibility(false);Bot->SetVisibility(false);
    }
    void Scan()
    {
        if(Guard) return;
        FVector Eye;FRotator Aim;
        PC->PlayerCameraManager->GetCameraViewPoint(Eye,Aim);
        FRotationMatrix Axes(Aim);
        int W,H; PC->GetViewportSize(W,H);
        FView View{Eye,Aim.Vector(),Axes.GetUnitAxis(EAxis::Y),Axes.GetUnitAxis(EAxis::Z),V(W,H),
            W*.5/FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle()*.5))};
        Best=-1;Locked=false;
        for(int I=0;I<Groups.Num();++I)
        {
            auto& G=Groups[I];
            bool Aligned=G.Measure(PC,View);
            if(I==4 && (!PC->GetCharacter()->GetCharacterMovement()->IsMovingOnGround() ||
                FMath::Abs(PC->GetCharacter()->GetActorLocation().Z-368)>6)) Aligned=false;
            if(G.Score>0 && (Best<0 || (!Locked && Aligned) || (Aligned==Locked && G.Score>Groups[Best].Score)))
            { Best=I;Locked=Aligned; }
        }
    }
    void PlaceWreck(FHangingPattern& G)
    {
        auto* Mesh=G.Wreck;
        if(!Mesh || !Mesh->GetStaticMesh()) return;
        const bool Tool=&G==&Groups[2];
        const double T=1.-G.Drop;
        const auto Bounds=Mesh->GetStaticMesh()->GetBounds();
        const double Scale=(Tool?116.:109.)/(2.*Bounds.BoxExtent.Z);
        // Rotate onto the back and use the mesh bounds to seat the object.
        const FRotator Rotation(0,90.+(Tool?22.:-14.)*T,-90.*T);
        const double Height=Bounds.BoxExtent.Y*Scale+.3;
        const FVector Center(1520,G.Eye.Y,FMath::Lerp(355.,Height,T*T));
        Mesh->SetWorldTransform(FTransform(Rotation,Center-Rotation.RotateVector(Bounds.Origin*Scale),FVector(Scale)));
    }
    bool Collect()
    {
        Scan();
        if(!Locked)
        {
            if(!OnRoad() && Best>=0) Guide.Miss(EAttempt::Fragments,Best);
            return false;
        }
        Guide.Pass(EAttempt::Fragments,Best);
        auto& G=Groups[Best];
        G.Taken=true;
        G.Model->SetVisibility(false);
        if(Best==2 || Best==3)
        {
            // The ropes and projection mesh stay hidden after assembly.
            G.Drop=1.;
            G.Wreck->SetVisibility(true);
            PlaceWreck(G);
            Say(G.Name+TEXT("  /  已损坏"));
        }
        else Say(G.Name+TEXT("  /  已拾取"));
        Armed=Groups[0].Taken && Groups[1].Taken;
        Companion=Groups[4].Taken;
        if(Armed && Gate) Gate->SetActorEnableCollision(false);
        UE_LOG(LogTemp,Display,TEXT("Hall acquired %d score %.2f gap %.2f"),Best,G.Score,G.Gap);
        Scan();return true;
    }
    bool Selected(const FBlock& B,const FView& Cam,const FEdit& E) const
    {
        if(!E.Valid()) return false;
        double R=B.Size*B.Timer.Scale*.5;
        for(int X:{-1,1}) for(int Y:{-1,1}) for(int Z:{0,2})
        {
            FVector P=B.Foot+FVector(X,Y,Z)*R;
            if(Cam.Depth(P)<1 || !E.Contains(Cam.Project(P))) return false;
        }
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(BlockView),false,PC->GetPawn());
        return PC->GetWorld()->LineTraceSingleByChannel(Hit,Cam.Eye,B.Body->GetActorLocation(),ECC_Visibility,Params) && Hit.GetActor()==B.Body;
    }
    double Base(const FView& Cam,const FEdit& E) const
    {
        double Limit=0;
        for(auto& B:Blocks) if(Selected(B,Cam,E)) Limit=FMath::Max(Limit,B.Timer.Scale);
        return Limit>0?Limit:1.;
    }
    bool Clear(const FBlock& B,double Scale) const
    {
        double R=B.Size*Scale*.5;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(BlockFit),false,B.Body);
        return !PC->GetWorld()->OverlapBlockingTestByChannel(B.Foot+FVector(0,0,R),FQuat::Identity,
            ECC_Pawn,FCollisionShape::MakeBox(FVector(R-.05)),Params);
    }
    void Commit(const FView& Cam,const FEdit& E)
    {
        // Freeze membership before a nearer resized block can occlude a farther one.
        TArray<FBlock*> Targets;
        for(auto& B:Blocks) if(Selected(B,Cam,E)) Targets.Add(&B);
        for(FBlock* Target:Targets)
        {
            FBlock& B=*Target;
            double Size=FMath::Min(5.,B.Timer.Scale*E.Scale);
            const int Index=int(Target-Blocks.GetData());
            if(!Clear(B,Size)){Guide.Miss(EAttempt::Block,Index);Say(TEXT("空间不足"));continue;}
            Guide.Pass(EAttempt::Block,Index);
            B.Resize(Size); B.Timer={Size,10.f};
        }
    }
    bool Input(FKey K,EInputEvent Event)
    {
        if(K==EKeys::LeftMouseButton && (Guard || Groups[0].Taken))
        {
            Blocking=Event!=IE_Released && Swing<=0;return true;
        }
        if(K==EKeys::RightMouseButton && (Guard || Groups[1].Taken))
        {
            if(Event==IE_Pressed && Swing<=0 && !Blocking) Swing=.55;
            return true;
        }
        return false;
    }
    void Impact()
    {
        if(Broken || Panels.IsEmpty()) return;
        FVector Eye; FRotator Aim; PC->GetPlayerViewPoint(Eye,Aim);
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(Hammer),false,PC->GetPawn());
        if(!PC->GetWorld()->SweepSingleByChannel(Hit,Eye,Eye+Aim.Vector()*195,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(10.f),Params)
            || !Panels.Contains(Hit.GetActor())) {Guide.Miss(EAttempt::Breach);return;}
        Guide.Pass(EAttempt::Breach);
        Broken=true;Seal->SetVisibility(false);
        for(auto* A:Panels) A->SetActorEnableCollision(false);
        Say(TEXT("门锁破裂"));
    }
    void Defend(double Dt,FVector P)
    {
        if(!Broken) return;
        if(Shatter<1)
        {
            Shatter+=Dt;
            for(int I=0;I<Panels.Num();++I)
            {
                auto* A=Panels[I];
                A->AddActorWorldOffset(FVector(120+(I*37)%210,(I%3-1)*100,125-710*Shatter)*Dt);
                A->AddActorWorldRotation(FRotator(275*Dt,Dt*I*18,75*Dt));
                if(Shatter>=1 || A->GetActorLocation().Z<0) A->SetActorHiddenInGame(true);
            }
        }
        if(P.X<900 || P.Y<-707)
        {
            if(P.Y<-707 && P.X>=900) Guide.Pass(EAttempt::Volley);
            if(VolleyLight) VolleyLight->SetIntensity(0.f);
            Flight=-1;Volley->SetVisibility(false);return;
        }
        if(Flight<0)
        {
            Delay-=Dt;
            if(VolleyLight)
            {
                VolleyLight->SetWorldLocation(FVector(RoadX()+1050,-790,140));
                VolleyLight->SetIntensity(8.f*FMath::Clamp(1.f-float(Delay)/.36f,0.f,1.f));
            }
            if(Delay>0)
            {
                if(Delay<.32)
                {
                    // Collapse the trails against the emitter until release.
                    Volley->SetWorldLocationAndRotation(FVector(RoadX()+1050,-790,110),FRotator(0,-90,0));
                    Volley->SetWorldScale3D(FVector(.035,1.,1.));
                    Volley->SetVisibility(true);
                }
                return;
            }
            Flight=0;Volley->SetVisibility(true);
        }
        double Last=-790+Flight*590;
        Flight+=Dt;
        double Y=-790+Flight*590;
        Volley->SetWorldLocationAndRotation(FVector(RoadX()+1050,Y,110),FRotator(0,-90,0));
        Volley->SetWorldScale3D(FVector(FMath::Clamp(Flight*6.,.035,1.),1.,1.));
        if(VolleyLight)
        {
            VolleyLight->SetWorldLocation(FVector(RoadX()+1050,Y,140));
            VolleyLight->SetIntensity(3.f+5.f*FMath::Max(0.f,1.f-float(Flight)*6.f));
        }
        if(Last<=P.Y+34 && Y>=P.Y-34 && P.Y<-95)
        {
            if(Blocking && PC->GetControlRotation().Vector().Y<-.5) Say(TEXT("正面格挡"));
            else
            {
                auto* Ch=PC->GetCharacter();
                Ch->SetActorLocation(FVector(RoadX()+1050,0,99));
                Ch->GetCharacterMovement()->StopMovementImmediately();
                PC->SetControlRotation(FRotator(0,-90,0));
                Guide.Miss(EAttempt::Volley);Say(TEXT("被击中  /  已重置"));
            }
            Y=160;
        }
        if(Y>140){Flight=-1;Delay=.45;Volley->SetVisibility(false);if(VolleyLight) VolleyLight->SetIntensity(0.f);}
    }
    void Tick(float Dt)
    {
        auto* Ch=PC->GetCharacter();
        if(!Ch) return;
        FVector P=Ch->GetActorLocation();
        Elapsed+=Dt;Notice-=Dt;
        if(!Guard)
        {
            Scan();
            for(auto& B:Blocks) if(B.Timer.Seconds>0 && (B.Timer.Seconds-=Dt)<=0)
            {
                if(B.Timer.Scale<1 && !Clear(B,1)){B.Timer.Seconds=.05f;continue;}
                B.Timer={};B.Resize(1.);
            }
            for(auto& G:Groups) if(G.Drop>0)
            {
                G.Drop=FMath::Max(0.,G.Drop-Dt/.82);
                PlaceWreck(G);
                if(G.Drop==0.) UE_LOG(LogTemp,Display,TEXT("Scrap landed %s"),*GetNameSafe(G.Wreck->GetStaticMesh()));
            }
            if(Armed && Gate)
            {
                Gate->SetActorLocation(FVector(2408,0,405));

            }
        }
        Raise=FMath::FInterpConstantTo(Raise,Blocking?1.:0.,double(Dt),5.);
        if(Swing>.32 && Swing-Dt<=.32 && OnRoad()) Impact();
        Swing=FMath::Max(0.,Swing-Dt);
        Defend(Dt,P-FVector(RoadX(),0,0));
        FVector Eye; FRotator Aim; PC->GetPlayerViewPoint(Eye,Aim);
        auto Equip=[&](UStaticMeshComponent* M,bool Has,FVector At,FRotator Tilt,double Scale)
        {
            M->SetVisibility(Has);
            if(Has) M->SetWorldTransform(FTransform(Aim.Quaternion()*Tilt.Quaternion(),Eye+Aim.RotateVector(At),FVector(Scale)));
        };
        double Arc=FMath::Sin(PI*Swing/.55);
        Equip(Shield,Guard || Groups[0].Taken,FVector(39,-25+19*Raise,-30+15*Raise),FRotator(5,75+15*Raise,6-6*Raise),.235);
        Equip(Hammer,Guard || Groups[1].Taken,FVector(34+9*Arc,24-19*Arc,-16-2*Arc),FRotator(-62*Arc,-24,-13+30*Arc),.175);
        if(Companion)
        {
            FVector Target=P+FRotator(0,Aim.Yaw,0).RotateVector(FVector(68,-53,77+5*FMath::Sin(Elapsed*3)));
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(Bot),false,Ch);
            if(PC->GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target,ECC_Visibility,Params)) Target=Hit.Location+Hit.Normal*15;
            FVector Next=!Bot->IsVisible() || FVector::Dist(Target,Bot->GetComponentLocation())>240?Target:FMath::VInterpTo(Bot->GetComponentLocation(),Target,Dt,6);
            Bot->SetVisibility(true);
            Bot->SetWorldTransform(FTransform(FRotator(0,Aim.Yaw+90,0),Next,FVector(.098)));
        }
    }
};

