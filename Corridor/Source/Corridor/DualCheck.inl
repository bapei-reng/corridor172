    if(S.Dual && FParse::Param(FCommandLine::Get(),TEXT("DualCheck")) && PlayerOwner->GetCharacter())
    {
        auto& P=*S.Dual;
        auto* Ch=PlayerOwner->GetCharacter();
        auto Key=[&](FKey K,EInputEvent Ev=IE_Pressed){Handle(K,Ev,0);};
        auto Stand=[&](double X,double Y,double Yaw=0.){
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(FVector(X,Y,98.15),false,nullptr,ETeleportType::TeleportPhysics);
            PlayerOwner->SetControlRotation(FRotator(0,Yaw,0));
        };
        auto Shot=[&](const TCHAR* Label){FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("P4_%s.png"),Label),false,false);};
        auto Select=[&](int I){
            Key(EKeys::Tab);ensureAlways(S.Editing);
            ensureAlways(!S.Hall->Bot->IsVisible() && !S.Hall->Hammer->IsVisible());
            auto& M=P.Bands[I];
            V Lo=S.Cam.Size,Hi(0,0);
            for(int J=0;J<M.Pose.Num();++J)
            {
                V Q=S.Cam.Project(P.Point(M.Pose[J],M.Key[J].X+M.Depth));
                Lo.X=FMath::Min(Lo.X,Q.X);Lo.Y=FMath::Min(Lo.Y,Q.Y);
                Hi.X=FMath::Max(Hi.X,Q.X);Hi.Y=FMath::Max(Hi.Y,Q.Y);
            }
            S.Drawing=true;S.Anchor=Lo-V(7,7);Drag(Hi+V(7,7));S.Drawing=false;
            P.Preview(S.Cam,S.Edit);
            UE_LOG(LogTemp,Display,TEXT("Dual stage=%d band=%d selected=%d view=%s"),P.Stage,I,P.Pick,*S.Cam.Eye.ToString());
            ensureAlways(P.Pick==I);
        };
        auto Solve=[&](int I){
            Select(I);auto& M=P.Bands[I];
            Key(EKeys::MouseScrollUp);ensureAlways(S.Edit.Scale==1.);
            if(P.Stage==3){Key(EKeys::E);Key(EKeys::F);ensureAlways(!S.Edit.Mirror && S.Edit.Angle==0);}
            else if(I==0) Key(EKeys::F);
            else if(I==1) for(int J=0;J<17;++J) Key(EKeys::Q);
            V Delta(0,0);
            if(P.Stage==3) Delta=V(-M.Depth*S.Cam.Focal/P.D,63.);
            else
            {
                for(int J=0;J<M.Pose.Num();++J)
                    Delta+=S.Cam.Project(P.Plane(M.Gear[J],false))-S.Edit.Apply(S.Cam.Project(P.Point(M.Pose[J],M.Key[J].X+M.Depth)));
                Delta/=M.Pose.Num();
            }
            S.Moving=true;S.Anchor=V::ZeroVector;Drag(S.Edit.Dest+Delta);S.Moving=false;
            P.Preview(S.Cam,S.Edit);ensureAlways(P.Ready);
        };
        if(TestFrame>=470 && TestFrame<705)
        {
            FVector L=Ch->GetActorLocation();
            if(L.X>2380 && L.Y<-70) PlayerOwner->SetControlRotation(FRotator(0,90,0));
            if(L.Y>=-70) PlayerOwner->SetControlRotation(FRotator::ZeroRotator);
        }
        switch(++TestFrame)
        {
            case 3:PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));break;
            case 32:Shot(TEXT("Shell"));Key(EKeys::RightMouseButton);break;
            case 69:ensureAlways(P.Stage==1);Stand(464,0);break;
            case 87:Shot(TEXT("Front"));Select(0);Key(EKeys::F);Key(EKeys::Tab);
                ensureAlways(P.Bands[0].Time==10 && !P.Bands[0].Locked);
                AdvanceTimers(9.9f);ensureAlways(P.Bands[0].Time>0);
                AdvanceTimers(.2f);ensureAlways(P.Bands[0].Pose==P.Bands[0].Initial);break;
            case 92:Solve(0);break;
            case 108:Shot(TEXT("Mirror"));break;
            case 109:Key(EKeys::Tab);ensureAlways(P.Count==1);break;
            case 112:Solve(1);break;
            case 130:Shot(TEXT("Turn"));break;
            case 131:Key(EKeys::Tab);break;
            case 134:Solve(2);break;
            case 151:Shot(TEXT("Gear"));break;
            case 153:Key(EKeys::Tab);ensureAlways(P.Stage==2);Stand(947,-1050);break;
            case 190:Shot(TEXT("Beam"));break;
            case 209:ensureAlways(Ch->GetActorLocation().X<650 && P.Stage==2);Stand(967,-1050);Key(EKeys::LeftMouseButton);break;
            case 247:Shot(TEXT("Block"));break;
            case 264:ensureAlways(P.Stage==3);Key(EKeys::LeftMouseButton,IE_Released);Stand(1500,-1036,90);break;
            case 281:Shot(TEXT("Side"));Solve(0);break;
            case 297:Shot(TEXT("Depth"));break;
            case 299:Key(EKeys::Tab);break;
            case 303:Solve(1);Key(EKeys::Tab);break;
            case 307:Solve(2);break;
            case 325:Shot(TEXT("Key"));break;
            case 327:Key(EKeys::Tab);ensureAlways(P.Stage==4);break;
            case 333:Key(EKeys::Tab);ensureAlways(P.Stage==4);Stand(560,-940,45);break;
            case 353:Shot(TEXT("Align"));break;
            case 355:Key(EKeys::Tab);ensureAlways(P.Stage==5);break;
            case 378:Shot(TEXT("Merge"));break;
            case 384:Stand(2320,0);break;
            case 392:Shot(TEXT("Lock"));break;
            case 465:Shot(TEXT("Open"));Stand(560,-940);break;
            case 469:PlayerOwner->ConsoleCommand(TEXT("Input.+key W"));break;
            case 705:
                PlayerOwner->ConsoleCommand(TEXT("Input.-key W"));
                UE_LOG(LogTemp,Display,TEXT("Dual finish stage=%d complete=%d bot=%d x=%.1f"),P.Stage,P.Complete,S.Hall->Companion,Ch->GetActorLocation().X);
                ensureAlways(P.Complete);Shot(TEXT("Finish"));break;
        }
    }

