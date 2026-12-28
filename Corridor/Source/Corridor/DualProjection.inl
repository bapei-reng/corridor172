// Each strip is seen from two perpendicular eyes. For height parameter t,
// screen heights are t(1+u/D) at A and t(1-w/D) at B. Solving the two
// viewing rays for u and w yields one shared point, even after a B drag.
struct FDualProjection
{
    static constexpr double D=1050;
    const FVector Center{1500,0,162}, A{450,0,162}, B{1500,-1050,162}, C{550,-950,162};
    const FVector Diag=FVector(1,1,0).GetSafeNormal(), Across=FVector(-1,1,0).GetSafeNormal();
    const FColor Gold{255,167,56},Ice{55,231,250},Grey{76,102,129};
    struct FBand
    {
        Poly Gear,Key,Initial,Pose,Show;
        double Home=0,Depth=0,Preview=0;
        float Time=0;
        bool Locked=false;
    };
    FBand Bands[3];
    FHallStage* Gear=nullptr;
    APlayerController* PC=nullptr;
    UProceduralMeshComponent *Metal=nullptr,*Guide=nullptr,*Light=nullptr;
    TArray<AActor*> Cover;
    AActor *Gate=nullptr,*Lock=nullptr;
    FVector LockBase;
    int Stage=0,Pick=-1,Framed=-1,Count=0,Score=0;
    bool Ready=false,Complete=false,Charged=false;
    double Pulse=0,Merge=0,ShellTime=0,Scan=0;
    FString Note;
    V Miss;
    FEdit Last;
    bool Cached=false;
    FVector Eye() const {return PC->PlayerCameraManager->GetCameraLocation();}
    FVector Aim() const {return PC->PlayerCameraManager->GetCameraRotation().Vector();}
    FVector Site() const {return Stage<=1?A:Stage<=3?B:C;}
    FVector Direction() const {return Stage<=1?FVector::ForwardVector:Stage<=3?FVector::RightVector:Diag;}
    static V Front(double U,double T){return {U,T*(1+U/D)};}
    static V Side(double W,double T){return {W,T*(1-W/D)};}
    FVector Point(V P,double W) const
    {
        return A+FVector(D,P.X,-P.Y)*((D-W)/(D+W*P.X/D));
    }
    V Project(FVector P,bool SideView) const
    {
        FVector R=P-(SideView?B:A);
        return V(SideView?-R.X:R.Y,-R.Z)*(D/FMath::Max(1.,SideView?R.Y:R.X));
    }
    FVector Plane(V P,bool SideView,double K=1.) const
    {
        return SideView?B+FVector(-P.X,D,-P.Y)*K:A+FVector(D,P.X,-P.Y)*K;
    }
    static bool Shape(double X,double T,bool Key)
    {
        if(Key)
        {
            double Ring=X*X+FMath::Square(T+129.);
            return (Ring<93*93 && Ring>46*46) || (T>=-51 && T<222 && FMath::Abs(X)<24)
                || (X>=0 && X<101 && T>164 && T<207) || (X>=0 && X<72 && T>103 && T<136);
        }
        const double R=FMath::Sqrt(X*X+T*T);
        const double Angle=FMath::Atan2(T,X);
        const bool Tooth=FMath::Cos(12*Angle)>.14;
        // The indexing cut makes the upper part handed.
        return R>=55 && R<(Tooth?222.:183.) && !(X>49 && X<99 && T<-118);
    }
    static TArray<V> Intervals(double T,bool Key)
    {
        TArray<V> Segs;
        bool On=false;
        double L=0;
        for(int X=-224;X<=224;++X)
        {
            bool Hit=Shape(X,T,Key);
            if(Hit && !On) L=X;
            if(!Hit && On) Segs.Add(V(L,X));
            On=Hit;
        }
        return Segs;
    }
    // Split by relative arc length so no patch spans a hole in either image.
    static void Stripe(FBand& Band,double T)
    {
        auto Left=Intervals(T,false),Right=Intervals(T,true);
        if(!Left.Num() || !Right.Num()) return;
        auto Length=[](const Poly& P){double L=0;for(V S:P)L+=S.Y-S.X;return L;};
        double L=Length(Left),R=Length(Right);
        int I=0,J=0;
        while(I<Left.Num() && J<Right.Num())
        {
            auto& U=Left[I];auto& W=Right[J];
            double F=FMath::Min((U.Y-U.X)/L,(W.Y-W.X)/R);
            for(int K:{0,1,2,3})
            {
                double Y=T+(K<2?-1.:1.);
                bool End=K==1||K==2;
                Band.Gear.Add(Front(U.X+(End?F*L:0.),Y));
                Band.Key.Add(Side(W.X+(End?F*R:0.),Y));
            }
            U.X+=F*L;W.X+=F*R;
            if(U.Y-U.X<.0001) ++I;
            if(W.Y-W.X<.0001) ++J;
        }
    }
    static void Quad(FTriangles& M,FVector P,FVector Q,FVector R,FVector S,FColor Tint)
    {
        FColor Col=VentPattern::MeshColor(Tint);
        M.Tri(P,Q,R,Col);M.Tri(P,R,S,Col);
    }
    static void Rod(FTriangles& M,FVector P,FVector Q,FVector Width,FColor Tint)
    {
        Quad(M,P-Width,Q-Width,Q+Width,P+Width,Tint);
    }
    void Contours()
    {
        FTriangles T;
        if(Stage==1 || Stage==3)
        {
            const bool SideView=Stage==3;
            auto Line=[&](double X,double Y,double U,double W)
            {
                V L=SideView?Side(X,Y):Front(X,Y),R=SideView?Side(U,W):Front(U,W);
                V H=V(-(R-L).Y,(R-L).X).GetSafeNormal()*1.75;
                auto At=[&](V P){return Plane(P,SideView,.67);};
                Quad(T,At(L-H),At(R-H),At(R+H),At(L+H),Ice);
            };
            for(int Y=-221;Y<222;Y+=2) for(V S:Intervals(Y,SideView))
            {
                for(double X:{S.X,S.Y}) Line(X,Y-1.6,X,Y+1.6);
                for(int Sign:{-1,1}) for(int X=int(S.X);X<int(S.Y);++X)
                    if(!Shape(X,Y+Sign*2,SideView)) Line(X,Y+Sign,X+1,Y+Sign);
            }
        }
        T.Upload(Guide);
    }
    void Render()
    {
        FTriangles T;
        for(int I=0;I<3;++I)
        {
            const auto& M=Bands[I];
            for(int J=0;J<M.Show.Num();J+=4)
            {
                auto At=[&](int K){return Point(M.Show[J+K],M.Key[J+K].X+M.Preview);};
                const int Row=FMath::RoundToInt(M.Gear[J].Y/(1+M.Gear[J].X/D))+222;
                bool Lit=Row%18==0 || Row%148==0 || Row%148==146;
                const bool Active=!M.Locked && Stage!=2;
                const FColor Edge=Active?Gold:Ice;
                const FColor Body=Active?(I==Pick?FColor(217,136,50):FColor(163,96,39)):Grey;
                Quad(T,At(0),At(1),At(2),At(3),Lit?Edge:Body);
                for(int K:{0,1})
                {
                    const FVector P=At(K),Q=At(3-K);
                    const FVector In=(At(1-K)-P).GetSafeNormal()*3.;
                    Quad(T,P,Q,Q+In,P+In,Edge);
                }
            }
        }
        T.Upload(Metal);
    }
    void Init(APlayerController* Owner,UMaterialInterface* Ink,FHallStage* Equipment)
    {
        PC=Owner;Gear=Equipment;
        auto* Root=PC->GetWorld()->SpawnActor<AActor>();
        Metal=Layer(Root,Ink);Guide=Layer(Root,Ink);Light=Layer(Root,Ink);
        for(TActorIterator<AActor> It(PC->GetWorld());It;++It)
        {
            if(It->ActorHasTag(TEXT("DualCover"))) Cover.Add(*It);
            if(It->ActorHasTag(TEXT("DualGate"))) Gate=*It;
            if(It->ActorHasTag(TEXT("DualLock"))){Lock=*It;LockBase=It->GetActorLocation();}
        }
        for(int Y=-221;Y<222;Y+=2) Stripe(Bands[(Y+222)/148],Y);
        for(int I=0;I<3;++I)
        {
            auto& M=Bands[I];
            M.Home=M.Depth=M.Preview=I==0?210.:I==1?-211.:176.;
            for(V Q:M.Gear)
            {
                if(I==0) Q.X=-Q.X-443;
                if(I==1) Q=Q.GetRotated(90.)+V(414,0);
                if(I==2) Q+=V(-443,0);
                M.Initial.Add(Q);
            }
            M.Show=M.Pose=M.Initial;
        }
        Render();
        // Recessed guard panels with a split amber strike marker.
        FTriangles Face;
        for(int I=-2;I<=2;++I) for(int J=0;J<4;++J)
        {
            FVector O(271,I*66,42+84*J);
            FVector U(0,30,0),H(0,0,39);
            Quad(Face,O-U-H,O+U-H,O+U+H,O-U+H,FColor(34,47,62));
            for(int Sign:{-1,1})
            {
                FVector L=O+FVector(-.5,Sign*26,0);
                Rod(Face,L-H*.86,L+H*.86,FVector(0,1,0),Grey);
                for(int R:{-1,1})
                {
                    FVector Bolt=L+FVector(-.5,0,31*R);
                    Rod(Face,Bolt-FVector(0,0,1.5),Bolt+FVector(0,0,1.5),FVector(0,1.5,0),Ice);
                }
            }
            if(I!=0) for(int N=-1;N<=1;++N)
            {
                FVector L=O+FVector(-1,15*N,0);
                Rod(Face,L+FVector(0,-6,-15),L+FVector(0,6,15),FVector(0,2,0),I==1||I==-1?Gold:Grey);
            }
        }
        for(int J=0;J<48;++J)
        {
            auto R=[&](int K,double Radius){V Q=V(Radius,0).GetRotated(K*7.5);return FVector(267,Q.X,162+Q.Y);};
            if(J%12!=0) Quad(Face,R(J,29),R(J+1,29),R(J+1,32),R(J,32),Gold);
        }
        Rod(Face,{266,-11,151},{266,6,168},{0,2.2,-.4},Ice);
        Rod(Face,{266,-2,176},{266,14,160},{0,3.5,3.5},Ice);
        Face.Upload(Light);
    }
    bool AtView() const
    {
        return FVector::Dist(Eye(),Site())<65 && (Aim()|Direction())>.96;
    }
    void Preview(const FView& Cam,const FEdit& E)
    {
        if(Cached && Last.Source==E.Source && Last.Dest==E.Dest && Last.Half==E.Half &&
            Last.Angle==E.Angle && Last.Mirror==E.Mirror) return;
        Cached=true;Last=E;
        const bool SideView=Stage==3;
        int N=0;
        Pick=Framed=-1;Score=0;Ready=false;
        for(int I=0;I<3;++I)
        {
            auto& M=Bands[I];
            M.Show=M.Pose;M.Preview=M.Depth;
            if(!E.Valid() || M.Locked) continue;
            bool All=true;
            for(int J=0;J<M.Pose.Num();++J)
            {
                V Pixel=Cam.Project(Point(M.Pose[J],M.Key[J].X+M.Depth));
                if(!E.Contains(Pixel)||Pixel.X<0||Pixel.Y<0||Pixel.X>=Cam.Size.X||Pixel.Y>=Cam.Size.Y){All=false;break;}
            }
            if(All){++N;Pick=I;}
        }
        if(N!=1){Pick=-1;Note=N>1?TEXT("选区重叠"):TEXT("未选中");Render();return;}
        Framed=Pick;
        auto& M=Bands[Pick];
        if(SideView)
            M.Preview=FMath::Clamp(M.Depth+(E.Dest.X-E.Source.X)*D/Cam.Focal,-320.,320.);
        else for(int J=0;J<M.Pose.Num();++J)
        {
            double W=M.Key[J].X+M.Depth;
            FVector R=Cam.Ray(E.Apply(Cam.Project(Point(M.Pose[J],W))));
            // Intersect the transformed screen ray with the fixed side-view column.
            double Den=R.X+W*R.Y/D;
            if(Den<.1){Pick=-1;break;}
            double Dist=(Center.X-Cam.Eye.X-W*(1+Cam.Eye.Y/D))/Den;
            V Q=Project(Cam.Eye+R*Dist,false);
            if(FMath::Abs(Q.X)>780 || FMath::Abs(Q.Y)>390){Pick=-1;break;}
            M.Show[J]=Q;
        }
        if(Pick<0){M.Show=M.Pose;Note=TEXT("超出范围");Render();return;}
        double MaxGap=0;
        for(int J=0;J<M.Show.Num();++J)
        {
            const V Goal=SideView?M.Key[J]:M.Gear[J];
            V P=Cam.Project(Point(M.Show[J],M.Key[J].X+M.Preview));
            const V Target=Cam.Project(Plane(Goal,SideView,.67));
            double Gap=FVector2D::Distance(P,Target)*D/Cam.Focal;
            if(Gap>MaxGap){MaxGap=Gap;Miss=Target;}
        }
        // Require the physical fit as well as the current screen alignment.
        double Fit=SideView?FMath::Abs(M.Preview):0.;
        if(!SideView) for(int J=0;J<M.Show.Num();++J) Fit=FMath::Max(Fit,(M.Show[J]-M.Gear[J]).Size());
        Ready=Fit<=19 && MaxGap<=30;
        Score=Ready?100:FMath::Clamp(FMath::RoundToInt(100.-FMath::Max(Fit,MaxGap)*.42),0,99);
        Note=Ready?TEXT("已对齐"):FString::Printf(TEXT("匹配 %d%%"),Score);
        Render();
    }
    void Commit(const FView& Cam,const FEdit& E,bool Apply)
    {
        Preview(Cam,E);
        if(Apply && Framed>=0)
        {
            const EAttempt Step=Stage==1?EAttempt::Front:EAttempt::Depth;
            if(Ready) Gear->Guide.Pass(Step,Framed);
            else Gear->Guide.Miss(Step,Framed);
        }
        if(Apply && Pick>=0)
        {
            FBand& M=Bands[Pick];
            M.Time=Ready?0:Lifetime;
            if(Ready)
            {
                M.Pose=M.Gear;
                if(Stage==3) M.Depth=0;
                M.Locked=true;++Count;
                if(Count==3)
                {
                    ++Stage;Count=0;
                    if(Stage==2) for(auto& Part:Bands) Part.Locked=false;
                    Contours();
                }
            }
            else {M.Pose=M.Show;M.Depth=M.Preview;}
        }
        for(auto& M:Bands){M.Show=M.Pose;M.Preview=M.Depth;}
        Pick=-1;Cached=Ready=false;Note.Reset();
        Render();
    }

    void FinishArt()
    {
        FTriangles T;
        const double F=FMath::SmoothStep(0.,1.,FMath::Clamp(Merge/1.5,0.,1.));
        for(int I:{-1,1})
        {
            const FVector Hub=Center-Diag*(I*(260.*(1-F)+2.));
            auto Map=[&](V P)
            {
                V R=I<0?P.GetRotated(F*120.):(P+V(0,129))*(.55-.29*F);
                return Hub+Across*R.X-FVector::UpVector*R.Y;
            };
            for(auto& M:Bands)
            {
                const auto& Points=I<0?M.Gear:M.Key;
                for(int J=0;J<Points.Num();J+=4)
                {
                    auto At=[&](int K){
                        V L=Points[J+K];
                        L.Y/=1.-I*L.X/D;
                        return Map(L);
                    };
                    const FColor Tint=I<0?(J%36?Grey:Ice):Gold;
                    Quad(T,At(0),At(1),At(2),At(3),Tint);
                }
            }
            for(int K=0;K<48;++K)
            {
                auto Rim=[&](int J,double R){
                    V P=V(R,0).GetRotated(J*7.5+F*180.);
                    return Hub+Across*P.X+FVector::UpVector*P.Y;
                };
                const double R=I<0?44.:16.;
                Quad(T,Rim(K,R),Rim(K+1,R),Rim(K+1,R+4),Rim(K,R+4),I<0?Ice:Gold);
            }
        }
        T.Upload(Metal);
    }
    bool MergeView() const
    {
        FVector Near=Center-Diag*262.-Eye(),Far=Center+Diag*262.-Eye();
        const double Gap=(Near.GetSafeNormal()-Far.GetSafeNormal()).Size()*D;
        return Gap<17 && (Aim()|Near.GetSafeNormal())>.968 && ((Eye()-Center)|Diag)<-400;
    }
    bool ConsumeTab()
    {
        if(Stage==1 || Stage==3)
        {
            Cached=false;
            const EAttempt Step=Stage==1?EAttempt::Front:EAttempt::Depth;
            if(!AtView()){Gear->Guide.Miss(Step,3);return true;}
            Gear->Guide.Pass(Step,3);
            return false;
        }
        if(Stage==4 && !MergeView()){Gear->Guide.Miss(EAttempt::Merge);return true;}
        if(Stage==4){Gear->Guide.Pass(EAttempt::Merge);Stage=5;Merge=0;UE_LOG(LogTemp,Display,TEXT("Dual merged")); }
        return true;
    }
    void Advance(float Dt,double PreviousSwing)
    {
        auto* Ch=PC->GetCharacter();
        if(!Ch) return;
        const FVector P=Ch->GetActorLocation();
        bool Dirty=false;
        for(auto& M:Bands) if(M.Time>0 && (M.Time-=Dt)<=0)
        {
            M.Pose=M.Show=Stage==1?M.Initial:M.Gear;
            M.Depth=M.Preview=M.Home;M.Time=0;Dirty=true;
        }
        if(Dirty) Render();
        if(Stage==0 && PreviousSwing>.32 && Gear->Swing<=.32)
        {
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(DualHammer),false,Ch);
            if(PC->GetWorld()->SweepSingleByChannel(Hit,Eye(),Eye()+Aim()*195,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(10),Params)
                && Cover.Contains(Hit.GetActor()))
            {
                for(auto* Part:Cover) Part->SetActorEnableCollision(false);
                Gear->Guide.Pass(EAttempt::Shell);
                Stage=1;Light->ClearAllMeshSections();Contours();
                UE_LOG(LogTemp,Display,TEXT("Dual shell broken"));
            }
            else Gear->Guide.Miss(EAttempt::Shell);
        }
        if(Stage>0 && ShellTime<1)
        {
            ShellTime+=Dt;
            for(int I=0;I<Cover.Num();++I)
            {
                auto* Part=Cover[I];
                Part->AddActorWorldOffset(FVector(65+I*3,(I%2?1:-1)*192,140-1170*ShellTime)*Dt);
                Part->AddActorWorldRotation(FRotator(160,I*23,94)*Dt);
                if(ShellTime>=1) Part->SetActorHiddenInGame(true);
            }
        }
        if(Stage==2)
        {
            const bool InLane=P.Y<-780 && P.X>660 && P.X<1700;
            Pulse=InLane?Pulse+Dt:0.;
            FTriangles T;
            if(InLane)
            {
                const FVector Emitter(1770,-1050,150);
                const double W=Pulse<1.55?2.:19.;
                const FVector Tip=P+FVector(0,0,12)+(Emitter-P).GetSafeNormal()*58.;
                const FVector Width=FVector::CrossProduct(Emitter-Tip,FVector::UpVector).GetSafeNormal();
                const FColor RayColor=Pulse<1.55?Gold:FColor(255,73,48);
                Rod(T,Emitter,Tip,Width*W,RayColor);
                Rod(T,Emitter+FVector(0,0,1),Tip+FVector(0,0,1),Width*W*.28,FColor::White);
                for(int J=0;J<32;++J)
                {
                    auto R=[&](int K,double Size){
                        V Q=V(Size,0).GetRotated(K*11.25);
                        return Emitter+FVector(0,Q.X,Q.Y);
                    };
                    const double Radius=58-25*FMath::Min(Pulse/1.55,1.);
                    Quad(T,R(J,Radius),R(J+1,Radius),R(J+1,Radius+5),R(J,Radius+5),RayColor);
                }
                if(Pulse>1.67)
                {
                    if(Gear->Blocking && Gear->Raise>.82 && (Aim()|(Emitter-Eye()).GetSafeNormal())>.70)
                    {
                        Gear->Guide.Pass(EAttempt::Beam);
                        Stage=3;Contours();Render();
                        UE_LOG(LogTemp,Display,TEXT("Dual shield deflected"));
                    }
                    else
                    {
                        Gear->Guide.Miss(EAttempt::Beam);
                        Ch->GetCharacterMovement()->StopMovementImmediately();
                        Ch->SetActorLocation(FVector(600,-1050,99),false,nullptr,ETeleportType::TeleportPhysics);
                        PC->SetControlRotation(FRotator::ZeroRotator);
                        UE_LOG(LogTemp,Display,TEXT("Dual beam reset"));
                    }
                    Pulse=0;T=FTriangles{};
                }
            }
            if(InLane || Light->GetNumSections()) T.Upload(Light);
        }
        if(Stage==4 && !Charged){Charged=true;FinishArt();}
        if(Stage==5)
        {
            if(Merge<3.)
            {
                Merge+=Dt;
                FinishArt();
                double T=FMath::SmoothStep(0.,1.,FMath::Clamp((Merge-1.3)/1.6,0.,1.));
                if(Gate) Gate->SetActorLocation(FVector(2710,0,190+420*T));
                if(Lock)
                {
                    const double Roll=120*FMath::SmoothStep(0.,1.,FMath::Clamp(Merge/1.3,0.,1.));
                    const FQuat Turn(FVector::ForwardVector,FMath::DegreesToRadians(Roll));
                    const FVector Shaft(LockBase.X,0,186);
                    Lock->SetActorLocationAndRotation(Shaft+Turn.RotateVector(LockBase-Shaft)+FVector(0,0,420*T),
                        Turn*FRotator(0,90,0).Quaternion());
                }
            }
            if(!Complete && Merge>=2.9 && P.X>2780 && FMath::Abs(P.Y)<155)
            {
                Complete=true;
                ChapterOne::Advance(PC);
            }
        }
    }
    FString Progress(bool Editing) const
    {
        if(Stage==0) return TEXT("外壳锁定");
        if(Stage==2) return Pulse>0?TEXT("光束充能"):TEXT("光束在线");
        if(Stage==4) return MergeView()?TEXT("已对齐"):TEXT("双重投影");
        if(Stage==5) return Complete?TEXT("前往升降台"):Merge<2.9?TEXT("归位中"):TEXT("出口已开启");
        return FString::Printf(TEXT("%s  %d/3    %s"),Stage==1?TEXT("A"):TEXT("B"),Count,Editing?*Note:TEXT(""));
    }
};
