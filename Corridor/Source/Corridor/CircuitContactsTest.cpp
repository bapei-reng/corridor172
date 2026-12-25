#include "CircuitContacts.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCircuitContactsTest, "Corridor.Circuit.Contacts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCircuitContactsTest::RunTest(const FString&)
{
    using namespace Circuit;
    // Map normalized template pixel centers to the corresponding texture texels.
    const FHomography Sample{{FVector3d(599./600.,0.,.5/600.),FVector3d(0.,399./400.,.5/400.),FVector3d(0.,0.,1.)}};
    TArray<FColor> Photo;
    Photo.Init(FColor::White,600*400);
    auto Read=[&]() { return MeasureContacts(Photo,FIntPoint(600,400),Sample); };
    auto Paint=[&](int Index,int Radius,FColor Color)
    {
        const int X0=int(Sockets[Index].X),Y0=int(Sockets[Index].Y);
        int Area=0;
        for (int Y=-Radius;Y<=Radius;++Y)
        for (int X=-Radius;X<=Radius;++X)
        {
            if (X*X+Y*Y >= Radius*Radius) continue;
            Photo[(Y+Y0)*600+X+X0]=Color;
            ++Area;
        }
        return Area;
    };
    const FColor Orange(241,100,9);
    TestEqual(TEXT("No orange in blank frame"),Read().Matches(),0);
    Paint(0,21,Orange);
    Paint(1,21,Orange);
    Paint(2,21,FColor::Blue);
    TestEqual(TEXT("Wrong color at third socket"),Read().Matches(),2);
    const int TargetArea=Paint(2,21,Orange);
    TestTrue(TEXT("All three disks"),Read().Connected());
    const int LargeArea=Paint(2,32,Orange);
    const auto Large=Read();
    TestTrue(TEXT("Union includes orange beyond socket"),FMath::Abs(Large.IoU[2]-double(TargetArea)/LargeArea)<1.e-6);
    TestFalse(TEXT("Perfect first two cannot compensate"),Large.Connected());
    Paint(2,32,FColor::White);
    const int SmallArea=Paint(2,12,Orange);
    TestTrue(TEXT("Intersection measures missing area"),FMath::Abs(Read().IoU[2]-double(SmallArea)/TargetArea)<1.e-6);
    TestEqual(TEXT("Invalid input"),MeasureContacts(Photo,FIntPoint(1,1),Sample).Matches(),0);
    return true;
}
#endif
