#include "CircuitRectification.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCircuitRectificationTest, "Corridor.Circuit.Rectification",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FCircuitRectificationTest::RunTest(const FString&)
{
    using namespace Circuit;
    using P = FVector2D;
    const FQuad Photo{P(76,56), P(562,119), P(597,336), P(112,390)};
    const FQuad Flat{P(0,0), P(599,0), P(599,399), P(0,399)};
    FHomography F, R;
    if (!TestTrue(TEXT("CS172 example"), Solve(Photo,Flat,F,R))) return false;
    P Q, Back;
    for (int I=0; I<4; ++I)
    {
        TestTrue(TEXT("Corner"), F.Project(Photo[I],Q) && Q.Equals(Flat[I],1.e-7));
        TestTrue(TEXT("Inverse corner"), R.Project(Flat[I],Q) && Q.Equals(Photo[I],1.e-7));
    }
    TestTrue(TEXT("Independent interior reference"), F.Project(P(350,210),Q) &&
        Q.Equals(P(254.129460644857,180.0032456631),1.e-7));
    for (int Y=0;Y<400;Y+=19)
        for (int X=0;X<600;X+=25)
            TestTrue(TEXT("Round trip"), R.Project(P(X,Y),Q) && F.Project(Q,Back) && Back.Equals(P(X,Y),1.e-7));
    TestFalse(TEXT("Duplicate"), Solve({Photo[0],Photo[0],Photo[2],Photo[3]},Flat,F,R));
    TestFalse(TEXT("Crossed"), Solve({Photo[0],Photo[2],Photo[1],Photo[3]},Flat,F,R));
    TestFalse(TEXT("Collinear"), Solve({P(0,0),P(1,0),P(2,0),P(0,1)},Flat,F,R));
    TestFalse(TEXT("Nearly collinear"), Solve({P(0,0),P(1,0),P(2,1.e-9),P(0,1)},Flat,F,R));
    TestFalse(TEXT("Invalid target"), Solve(Photo,{Flat[0],Flat[1],Flat[3],Flat[2]},F,R));
    TestTrue(TEXT("Last valid solution retained"), R.Project(Flat[1],Q) && Q.Equals(Photo[1],1.e-7));
    TestTrue(TEXT("Identity"), Solve(Flat,Flat,F,R) && F.Project(P(220,71),Q) && Q.Equals(P(220,71),1.e-7));
    return true;
}
#endif
