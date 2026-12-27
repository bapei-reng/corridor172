#pragma once
#include "CoreMinimal.h"

// One instance per HUD. Outcome events are independent of rendering and world time.
enum class EAttempt : uint8
{
    Glass, Vent, Reflection, Fragments, Block, Breach, Volley,
    Aperture, Circuit, Bridge, Crossing, Shell, Front, Depth, Beam, Merge,
    Calibration, LiftAcross, LiftForward, LiftRide, SpectrumStep
};

struct FQuietGuide
{
    static constexpr double Duration=5.;
    static constexpr int Period=3;
    TMap<uint32,int32> Attempts;
    const TCHAR* Line=nullptr;
    double Started=0.;
    uint32 Speaking=MAX_uint32;

    static uint32 Id(EAttempt Step,int Target) {return (uint32(Step)<<16)|uint16(Target);}
    int Count(EAttempt Step,int Target=0) const {return Attempts.FindRef(Id(Step,Target));}
    bool Visible(double Now) const {return Line && Now-Started<Duration;}
    void Draw(class UCanvas* Canvas, class UFont* Face,bool UpperRight=false) const;
    void Pass(EAttempt Step,int Target=0)
    {
        const uint32 Key=Id(Step,Target);
        Attempts.Remove(Key);
        if(Key==Speaking){Line=nullptr;Speaking=MAX_uint32;}
    }
    void Miss(EAttempt Step,int Target=0)
    {
        const uint32 Key=Id(Step,Target);
        const int N=++Attempts.FindOrAdd(Key);
        if(N%Period) return;
        Speaking=Key;
        Started=FPlatformTime::Seconds();
        Line=Step==EAttempt::SpectrumStep?SpectrumRemark(Target,N/Period):Remark(Step,(N/Period)%2==0);
        UE_LOG(LogTemp,Display,TEXT("Guide step=%d target=%d misses=%d duration=%.1f"),int(Step),Target,N,Duration);
    }
    static const TCHAR* SpectrumRemark(int Step,int Tier)
    {
        static const TCHAR* Lines[][3]={
            {TEXT("喂，拱门和两翼可没用同一对颜色。"),TEXT("单看一层就想溜过去呀？"),TEXT("试试让拱门的两种颜色一起出力。")},
            {TEXT("这幅图有点眼熟吧？"),TEXT("亮暗不同的方格里也藏着同一扇门。"),TEXT("换种混色方式，看看哪条边留下来了。")},
            {TEXT("喂，你背后还有东西呢。"),TEXT("刚才那张图可没用完。"),TEXT("换个混色矩阵，找找那道光缝。")},
            {TEXT("还差一块。可别把老朋友忘了。"),TEXT("同一块板，还能换个混色方式呢。"),TEXT("找找那条断开的菱形轮廓。")},
            {TEXT("圆和叉，看着可不一样哦。"),TEXT("那些亮点的邻居都亮吗？"),TEXT("别把第二个圆也滤掉了。")},
            {TEXT("两种颜色里都有的线，挺碍事吧？"),TEXT("一样亮的地方，有办法抵消吗？"),TEXT("细线还要留着呢，别调过头了。")},
            {TEXT("别钉在地上呀，左右走两步看看。"),TEXT("两边都亮，说明前后两层还错着。"),TEXT("细碎的亮点还在？看看它们的邻居呀。")}
        };
        return Lines[FMath::Clamp(Step,0,6)][FMath::Clamp(Tier-1,0,2)];
    }
    static const TCHAR* Remark(EAttempt Step,bool Again)
    {
        switch(Step)
        {
        case EAttempt::SpectrumStep: return SpectrumRemark(0,1);
        case EAttempt::Glass:
            return Again?TEXT("先把洞的中心移到玻璃上，咱们再看覆盖率。"):TEXT("这儿容易看岔。咱们只看破洞，别算上墙皮。");
        case EAttempt::Vent:
            return Again?TEXT("咱们拿门框比一比，看看格栅哪边不合适。"):TEXT("别跟格栅较劲啦，转个方向试试？");
        case EAttempt::Reflection:
            return Again?TEXT("我找到个线索。看那条小分叉，试试镜像。"):TEXT("眼睛看累了吧？咱们一个点一个点地对。");
        case EAttempt::Fragments:
            return Again?TEXT("慢慢往旁边挪，接缝对上就好。"):TEXT("咦，你刚才一动，碎片之间的缝也跟着变了。");
        case EAttempt::Block:
            return Again?TEXT("咱们少放大一点试试，能放下就好。"):TEXT("这儿确实有点挤，得给方块留点空。");
        case EAttempt::Breach:
            return Again?TEXT("省点力气，走近些，对准门板再挥锤。"):TEXT("手腕还好吗？这锤子得靠近点才够得着门。");
        case EAttempt::Shell:
            return Again?TEXT("我躲远点，你站稳了再对准外壳挥锤。"):TEXT("小心手。再靠近一点，锤子就够得着外壳了。");
        case EAttempt::Volley:
            return Again?TEXT("把盾朝向子弹飞来的方向，慢慢往前走。"):TEXT("没伤着吧？下次让盾挡在你和子弹之间。");
        case EAttempt::Beam:
            return Again?TEXT("盾举起来也要时间，早点对准光源，别硬扛。"):TEXT("你还好吗？一看到光束充能就先举盾。");
        case EAttempt::Aperture:
            return Again?TEXT("我刚也差点漏了。看边上那几颗小齿。"):TEXT("看花眼了吧？咱们换个看法，看看挡板之间的空隙。");
        case EAttempt::Circuit:
            return Again?TEXT("顺序容易弄混，试试把镜像和旋转换个先后。"):TEXT("咱们一步步来。先看旋转时触点绕着哪儿转。");
        case EAttempt::Bridge:
            return Again?TEXT("顺着桥边看，哪儿还有错位就从哪儿调。"):TEXT("先别急着上桥，咱们再看看两边对齐了没。");
        case EAttempt::Crossing:
            return Again?TEXT("咱们走桥中间，离边上远点。慢点也没关系。"):TEXT("你没事吧？呼，我的散热风扇都转起来了。");
        case EAttempt::Front:
            return Again?TEXT("缺口要是反了，镜像一下就好，不用一直转。"):TEXT("这齿轮看久了真晕。找找缺的那颗齿就好。");
        case EAttempt::Depth:
            return Again?TEXT("左右慢慢拖，看看侧面那道缝是不是变小了。"):TEXT("正面看不出远近，咱们换到侧面看看？");
        case EAttempt::Merge:
            return Again?TEXT("一点点挪，等两个圆心重合。别急，我在呢。"):TEXT("两个光环叠在一起，看着挺费眼的。只看圆心就好。");
        case EAttempt::Calibration:
            return Again?TEXT("触点对上还没通？用滚轮把角点贴到板上。"):TEXT("看久了眼睛累吧？咱们一次只看一个触点。");
        case EAttempt::LiftAcross:
            return Again?TEXT("我帮你看方向。轨迹要朝对接台那边转。"):TEXT("咱们先看正面，把电梯轨迹转到水平方向。");
        case EAttempt::LiftForward:
            return Again?TEXT("从上往下看，试着把轨迹转向对接台。"):TEXT("走到这儿不容易。咱们低头看看承载台的轨迹。");
        case EAttempt::LiftRide:
            return Again?TEXT("等承载台靠近了再上，站中间些。我陪你。"):TEXT("你没事吧？先歇一会儿，我在这儿。");
        }
        return TEXT("歇一会儿也行，我陪着你。");
    }
};
