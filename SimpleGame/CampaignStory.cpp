#include "stdafx.h"
#include "CampaignWorld.h"
#include <iostream>

namespace proto
{
    namespace
    {
        float Length(V3 v)
        {
            return std::sqrt(Dot(v, v));
        }

        enum class Task
        {
            Evidence,
            Hunt,
            Defense,
            Decision
        };

        struct Story
        {
            int witnessTown, witnessRole, reportTown, reportRole;
            Task task;
            int sites;
            const wchar_t* introduction;
            const wchar_t* testimony;
            const wchar_t* objective;
            const wchar_t* resolution;
        };

        const Story stories[RegionCount] = {
            {1,
             0,
             0,
             0,
             Task::Evidence,
             2,
             L"저는 재울의 화덕지기 미라예요. 저녁마다 그릇을 하나 더 놓았는데, 어제는 물만 "
             L"끓였죠. 밀하의 곡식 수레가 오지 않았어요. 제분사 도윤은 제가 빚을 받으러 간다고 "
             L"생각할지도 몰라요. 남은 곡식을 따지러 온 게 아니라, 돌아오지 못한 사람을 찾는다고 "
             L"전해 주세요.",
             L"수레가 뒤집힌 날, 두 사람이 짐을 내려 생존자를 옮겼습니다. 제가 빚 장부를 먼저 "
             L"들여다본 건 부끄러운 일이군요. 재울 벌목길의 수레에서 운송표를 찾고, 조금 북쪽 불씨 "
             L"표지에서 사람들이 간 방향을 읽어 주세요.",
             L"벌목길에서 수레와 피난 표지를 조사한다",
             L"그 두 사람은 곡식보다 이웃을 먼저 살렸군요. 사람 이름부터 배급표에 쓰겠습니다. 내일 "
             L"첫 그릇은 밀하의 길손에게 내놓을게요."},
            {1,
             1,
             1,
             0,
             Task::Defense,
             1,
             L"저는 제분사 도윤입니다. 병자에게 곡식을 빼돌렸다는 말이 맞습니다. 풀어 말하면, "
             L"아무도 가려 하지 않는 집에도 밥이 필요했어요. 종을 다시 울리기 전에 수로를 살펴야 "
             L"합니다. 소리가 아이들 몰래 수로를 드나들었으니, 아이가 본 일을 먼저 들어 주세요.",
             L"전 밤마다 허수아비한테 빵을 줬어요. 진짜 받은 사람은 건너편 할머니였지만요. 물레 "
             L"옆에서 작은 것들이 기어 나와요. 제가 밧줄을 풀 테니 배급 수문을 열고 조금만 버텨 "
             L"주세요. 종이 두 번 울리면 물이 다 빠진 거예요.",
             L"갈대 수로를 열고 배급 시설을 12초간 지킨다",
             L"이번에는 수령인 이름을 지우지 않겠습니다. 종을 경보 대신 식사 시간에 울릴 거예요. "
             L"재울에도 밀가루를 보낼 수 있겠군요."},
            {4,
             0,
             2,
             0,
             Task::Evidence,
             3,
             L"공방장 연입니다. 밤에 난방을 끄면 아이가 얼고, 계속 켜면 옛 징집 명부가 작동합니다. "
             L"백서원 서린에게 갈라진 동력도를 보여 주세요. 그 사람은 우리 손재주를 시험하려 "
             L"들겠지만, 사본을 읽는 데는 그만한 사람이 없어요.",
             L"이 도면에는 세 개의 수동 차단기가 있습니다. 동원 기록과 난방 배관을 분리하려면 "
             L"검은못 채석장에서 시험등, 압력추, 차단기 순서로 확인하세요. 전승자가 전에 무엇을 "
             L"했는지는 공방의 구인 서류와 관계없습니다.",
             L"채석장의 시험등·압력추·차단기를 순서대로 전환한다",
             L"난방은 살아 있고 이름을 부르는 장치만 멎었습니다. 준이 공방에 주방을 낸다고 해서 "
             L"망치 하나를 치웠어요. 이제 여기서는 자기 일을 고를 수 있습니다."},
            {3,
             1,
             3,
             0,
             Task::Decision,
             1,
             L"해온이오. 물잠에서는 사람을 건너게 해 주면 저도 그날을 건너는 줄 알았습니다. 안개 "
             L"속에서 죽은 아들의 목소리가 납니다. 저 말고도 편지를 쓸 때마다 같은 대답을 듣는 "
             L"사람이 있어요. 세아의 이야기를 먼저 들어 주시오.",
             L"제 편지에는 아직 답장이 없어요. 그런데 밤마다 목소리는 한 글자도 다르게 답하지 "
             L"않아요. 물길의 청음판에서 새 질문을 해 보면 알 거예요. 기록을 남길지, 사람을 부르는 "
             L"공명을 끌지는 당신과 해온 씨가 함께 정했으면 해요.",
             L"청음판에서 목소리를 시험하고 기억을 보존할 방법을 선택한다",
             L"아들의 목소리를 한 번 더 듣고 싶기는 합니다. 그래도 이제 창문 너머로 들리는 사람이 "
             L"살아 있다는 걸 알아요. 오늘 배는 해 지기 전에 뜹니다."},
            {6,
             0,
             4,
             0,
             Task::Evidence,
             2,
             L"기록관 서린입니다. 백서원의 불은 책뿐 아니라 누가 갇혔는지도 지웠어요. 새벽터의 "
             L"나래는 나무패를 달고 여기서 뛰어 나온 사람입니다. 본인이 말한 것만 기록할 테니 그날 "
             L"어느 길을 걸었는지 직접 물어 주세요.",
             L"저를 도운 이와 문을 잠근 이가 모두 아르덴의 사람이라 했습니다. 처음에는 "
             L"피난처였어요. 떠나겠다고 하자 기록판이 우리를 연료처럼 셌고요. 백서원 순례길에서 "
             L"살아남은 사람들의 명부와 빈 징집 판본을 나란히 보세요.",
             L"순례길 제단의 피난 명부와 불탄 징집 판본을 대조한다",
             L"장치의 작동법은 거두고 피해자의 이름을 사람들에게 돌려주겠습니다. 아르덴이 처음에 "
             L"무엇을 지키려 했는지와 그가 끝내 무엇을 했는지를 둘 다 적을게요."},
            {5,
             1,
             5,
             0,
             Task::Hunt,
             1,
             L"로엔이야. 새벽터까지 사람을 보내야 하는데 바깥에서 불빛을 따라오는 것들이 있어. 내 "
             L"칼이 먼저 나가지 않도록 보급관 은에게 전할 말을 부탁할게. 사람을 내보내는 길은 "
             L"칼집을 뽑는 것과 다른 일이니까.",
             L"보급관 은이에요. 남은 수레는 셋, 걷지 못하는 사람은 일곱입니다. 왕좌에 돌진하자는 "
             L"말은 접어 두세요. 대피로의 검은 표지를 확인하면 흑무 사냥꾼이 모습을 드러낼 거예요. "
             L"그 무리를 걷어 내면 수레가 움직입니다.",
             L"대피로를 위협하는 흑무 사냥꾼 무리를 토벌한다",
             L"마지막 수레가 새벽터에 도착했어. 저쪽 종탑에 불이 들어오면 오늘 밤은 무기를 "
             L"내려놓자. 우리가 지키려던 건 왕좌가 아니라 그 수레에 탄 사람들이야."},
            {2,
             0,
             6,
             0,
             Task::Decision,
             1,
             L"정착관 나래예요. 집을 드리겠다는 약속보다 문을 잠글 열쇠를 직접 고를 권리를 "
             L"약속하고 싶어요. 검은못 공방장 연에게 수문의 잠금쇠를 바꿀 방법을 물어 주세요. "
             L"장치가 열려야 짐을 내릴 수 있어요.",
             L"열쇠는 빚이나 혈통으로 받을 물건이 아닙니다. 새 철쇠의 설계는 다 됐어요. 새벽터 "
             L"개간지의 공개 주소판 앞에서 가족과 살 사람과 혼자 살 사람에게 답을 받고, 어떤 "
             L"방식으로 등록할지 정해 주세요.",
             L"공개 주소판에서 새 거처를 정하는 두 방식을 논의한다",
             L"주소가 생겼습니다. 열쇠를 쥔 손이 자꾸 떨리네요. 지금은 기뻐해도 되겠죠. 불러야 할 "
             L"이름이 있다면, 첫 불 앞에서 우리 스스로 부르겠습니다."},
            {8,
             0,
             7,
             0,
             Task::Evidence,
             2,
             L"솔바람의 일을 맡고 있어요. 폭풍에 쓰러진 나무가 길과 집을 함께 막았어요. 이웃 "
             L"마을의 책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 "
             L"있었는지 알고 싶어요.",
             L"솔바람에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"숲의 경계 표지와 무너진 다리를 조사한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {7,
             0,
             8,
             0,
             Task::Hunt,
             1,
             L"돌여울의 일을 맡고 있어요. 강 건너 약속한 구호 수레가 아직 오지 않았어요. 이웃 "
             L"마을의 책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 "
             L"있었는지 알고 싶어요.",
             L"돌여울에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"강가 구호 수레를 습격하는 무리를 토벌한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {10,
             0,
             9,
             0,
             Task::Defense,
             1,
             L"붉은재의 일을 맡고 있어요. 가마가 돌아갈수록 옛 명령이 사람을 불러 모아요. 이웃 "
             L"마을의 책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 "
             L"있었는지 알고 싶어요.",
             L"붉은재에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"가마 동력을 여는 동안 작업장을 지킨다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {9,
             0,
             10,
             0,
             Task::Decision,
             1,
             L"안개섬의 일을 맡고 있어요. 등대 신호가 사라져 배가 안개 속에서 맴돌아요. 이웃 "
             L"마을의 책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 "
             L"있었는지 알고 싶어요.",
             L"안개섬에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"등대의 잘못된 신호를 남길지 끌지 선택한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {12,
             0,
             11,
             0,
             Task::Evidence,
             2,
             L"별서리의 일을 맡고 있어요. 관측소의 불빛을 짐승들이 밤마다 좇아요. 이웃 마을의 "
             L"책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 있었는지 "
             L"알고 싶어요.",
             L"별서리에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"깨진 별판과 관측 기록을 대조한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {11,
             0,
             12,
             0,
             Task::Hunt,
             1,
             L"푸른문의 일을 맡고 있어요. 성벽 안의 피난민 명부에서 가족들이 빠져 있어요. 이웃 "
             L"마을의 책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 "
             L"있었는지 알고 싶어요.",
             L"푸른문에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"피난로의 사냥꾼 무리를 토벌한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {14,
             0,
             13,
             0,
             Task::Defense,
             1,
             L"고요숲의 일을 맡고 있어요. 요양원의 종이 아무도 없는 방에서 울려요. 이웃 마을의 "
             L"책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 있었는지 "
             L"알고 싶어요.",
             L"고요숲에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"요양원의 경보 장치를 끄는 동안 주민을 지킨다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {13,
             0,
             14,
             0,
             Task::Decision,
             1,
             L"은모래의 일을 맡고 있어요. 매몰된 창고에 남은 배급표를 약탈자가 노려요. 이웃 마을의 "
             L"책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 있었는지 "
             L"알고 싶어요.",
             L"은모래에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"배급 장부를 공개할 방법을 선택한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {16,
             0,
             15,
             0,
             Task::Evidence,
             2,
             L"해울의 일을 맡고 있어요. 허물어진 제방 탓에 주민들이 집을 비워야 해요. 이웃 마을의 "
             L"책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 있었는지 "
             L"알고 싶어요.",
             L"해울에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"제방의 손상 표지와 대피 기록을 조사한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {15,
             0,
             16,
             0,
             Task::Hunt,
             1,
             L"이슬골의 일을 맡고 있어요. 봉인된 온실의 독안개가 약초밭까지 번졌어요. 이웃 마을의 "
             L"책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 있었는지 "
             L"알고 싶어요.",
             L"이슬골에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"온실을 지키는 독안개 무리를 토벌한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {18,
             0,
             17,
             0,
             Task::Defense,
             1,
             L"노을성의 일을 맡고 있어요. 성문을 지키던 이들이 바깥 주민을 적으로 기록했어요. 이웃 "
             L"마을의 책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 일이 "
             L"있었는지 알고 싶어요.",
             L"노을성에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"성문을 여는 동안 대피 장소를 지킨다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."},
            {17,
             0,
             18,
             0,
             Task::Decision,
             1,
             L"새빛항의 일을 맡고 있어요. 항구의 마지막 신호를 되살리면 길손들이 돌아올 수 있어요. "
             L"이웃 마을의 책임자에게 먼저 상황을 전해 주세요. 누군가를 탓하기 전에 길에서 무슨 "
             L"일이 있었는지 알고 싶어요.",
             L"새빛항에서 온 소식이군요. 이 길은 우리 마을의 배급과 왕래에도 이어집니다. 현장의 "
             L"표지를 확인해 주세요. 사람이 다치지 않도록 장치를 고치고 위협이 있으면 물러서지 "
             L"말아 주세요.",
             L"귀환 신호에 실을 새 약속을 선택한다",
             L"소식이 돌아왔군요. 길이 열렸다는 건 내일도 누군가를 만날 수 있다는 뜻이겠지요. "
             L"서로의 몫을 지키면서 이웃 마을에도 오늘의 일을 전하겠습니다."}};

        V3 Site(int region, int index)
        {
            return CluePosition(region) + V3{float(index) * 5, 0, float(index) * -5};
        }

        const wchar_t* SiteName(int r, int i)
        {
            static const wchar_t* names[7][3] = {{L"뒤집힌 식량 수레", L"피난민의 불씨 표지"},
                                                 {L"배급 수문"},
                                                 {L"시험등", L"압력추", L"수동 차단기"},
                                                 {L"호수의 청음판"},
                                                 {L"피난 명부", L"불탄 징집 판본"},
                                                 {L"대피로의 검은 표지"},
                                                 {L"공개 주소판"}};
            return r < 7 ? names[r][i] : (i == 0 ? L"현장의 경계 표지" : L"남겨진 주민 기록");
        }
    } // namespace

    int CampaignWorld::CompletedTowns() const
    {
        return int(std::count(mainStage.begin(), mainStage.end(), 5));
    }

    ActorId CampaignWorld::StoryNpc(int region, int role) const
    {
        for (const auto& npc : scene->Query<TownNpc>(overworld, true))
        {
            if (npc.region == region && npc.role == role)
            {
                return npc.Id();
            }
        }
        return 0;
    }

    int CampaignWorld::TrackedQuest() const
    {
        if (trackedQuest >= 0 && mainStage[trackedQuest] < 5)
        {
            return trackedQuest;
        }
        int r = Region();
        if (mainStage[r] > 0 && mainStage[r] < 5)
        {
            return r;
        }
        int selected = -1;
        float best = 1e10f;
        V3 p = Player().WorldPosition();
        for (int n = 0; n < RegionCount; ++n)
        {
            if (mainStage[n] <= 0 || mainStage[n] >= 5)
            {
                continue;
            }
            auto d = TownPosition(n) - p;
            if (Dot(d, d) < best)
            {
                selected = n;
                best = Dot(d, d);
            }
        }
        if (selected >= 0)
        {
            return selected;
        }
        if (mainStage[r] == 5)
        {
            float nearest = 1e10f;
            for (int n = 0; n < RegionCount; ++n)
            {
                V3 delta = TownPosition(n) - p;
                if (mainStage[n] < 5 && Dot(delta, delta) < nearest)
                {
                    nearest = Dot(delta, delta);
                    r = n;
                }
            }
        }
        return r;
    }

    void CampaignWorld::CycleTrackedQuest()
    {
        int previous = TrackedQuest();
        for (int step = 1; step <= RegionCount; ++step)
        {
            int next = (previous + step) % RegionCount;
            if (mainStage[next] < 5)
            {
                trackedQuest = next;
                return;
            }
        }
    }

    const wchar_t* CampaignWorld::ObjectiveTitle() const
    {
        if (InFinalDungeon() || invasion)
        {
            return L"마지막 등불 · 흑무의 왕";
        }
        return Regions()[instance >= 0 ? Region() : TrackedQuest()].quest;
    }

    int CampaignWorld::QuestMarker(const TownNpc& npc) const
    {
        if (!npc.Alive())
        {
            return 0;
        }
        if (npc.role == 0 && mainStage[npc.region] == 0)
        {
            return 1;
        }
        for (int r = 0; r < RegionCount; ++r)
        {
            const auto& s = stories[r];
            if ((mainStage[r] == 1 && npc.region == s.witnessTown && npc.role == s.witnessRole) ||
                (mainStage[r] == 3 && npc.region == s.reportTown && npc.role == s.reportRole))
            {
                return 1;
            }
        }
        return npc.role == 1 && sideStage[npc.region] < 3 ? 2 : 0;
    }

    bool CampaignWorld::TalkMain(TownNpc& npc)
    {
        auto name = npc.DisplayName();
        // An arriving witness/report takes priority over the speaker's local introduction.
        for (int r = 0; r < RegionCount; ++r)
        {
            const auto& s = stories[r];
            if (mainStage[r] == 3 && npc.region == s.reportTown && npc.role == s.reportRole)
            {
                CompleteTown(r, npc.Id());
                std::wstring resolution = s.resolution;
                if (r == 3)
                {
                    resolution += mainChoice[r] == 1 ? L" 기록은 보관함에 두고 청음판은 껐소."
                                                     : L" 밀봉한 판은 세아와 가족에게 돌려주었소.";
                }
                else if (r == 6)
                {
                    resolution += mainChoice[r] == 1
                                      ? L" 공개를 원하는 사람의 주소부터 게시하겠습니다."
                                      : L" 봉인 장부는 열쇠를 받은 주민들만 열 수 있어요.";
                }
                Show(name, resolution);
                return true;
            }
            if (mainStage[r] == 1 && npc.region == s.witnessTown && npc.role == s.witnessRole)
            {
                mainStage[r] = 2;
                trackedQuest = r;
                RecordEvent(WorldEventKind::Quest, r, L"증언을 들었다", name, npc.Id());
                Show(name, s.testimony);
                return true;
            }
        }
        if (npc.role != 0)
        {
            return false;
        }
        int r = npc.region;
        if (mainStage[r] == 0)
        {
            mainStage[r] = 1;
            questTracking[r] = true;
            trackedQuest = r;
            RecordEvent(WorldEventKind::Quest, r, L"마을 의뢰 수락", Regions()[r].quest, npc.Id());
            Show(name, stories[r].introduction);
        }
        else
        {
            if (mainStage[r] < 5)
            {
                trackedQuest = r;
            }
            Show(name, mainStage[r] == 5 ? stories[r].resolution : MainQuestObjective(r));
        }
        return true;
    }

    void CampaignWorld::CompleteTown(int r, ActorId speaker)
    {
        mainStage[r] = 5;
        ++hope;
        GrantEquipment(ItemDatabase::Get().Reward(r, false));
        GainXp(55);
        Player().hp = MaxHp();
        RecordEvent(
            WorldEventKind::Quest, r, L"마을의 메인 의뢰 완료", stories[r].resolution, speaker);
        RefreshThreatScale();
    }

    void CampaignWorld::SpawnStoryPoints()
    {
        for (int r = 0; r < RegionCount; ++r)
        {
            for (int i = 0; i < stories[r].sites; ++i)
            {
                scene->Spawn<CampaignPoint>(overworld, r, 5 + i, ResolveStand(Site(r, i)));
            }
        }
        scene->Spawn<CampaignPoint>(overworld, FinalRegion, 8, ResolveStand(FinalPortalPosition()));
        static const V3 offsets[] = {{8, 2.4f, -13}, {-11, 2.f, 12}, {5, .5f, -5}};
        for (int r = 0; r < RegionCount; ++r)
        {
            for (V3 offset : offsets)
            {
                scene->Spawn<CampaignPoint>(overworld, r, 9, TownPosition(r) + offset);
            }
        }
    }

    V3 CampaignWorld::ResolveStand(V3 wanted) const
    {
        if (overworldMap->CanStand(wanted, .5f))
        {
            return wanted;
        }
        for (int radius = 1; radius < 12; ++radius)
        {
            for (int i = 0; i < 16; ++i)
            {
                float a = i * Pi / 8;
                V3 p = wanted + V3{std::cos(a) * radius, 0, std::sin(a) * radius};
                if (overworldMap->CanStand(p, .5f))
                {
                    return p;
                }
            }
        }
        return wanted;
    }

    void CampaignWorld::RefreshStoryPoints()
    {
        for (auto& point : scene->Query<CampaignPoint>(overworld))
        {
            if (point.kind >= 5 && point.kind <= 7)
            {
                point.visible =
                    mainStage[point.region] == 2 && storyEvidence[point.region] == point.kind - 5;
            }
            else if (point.kind == 8 || point.kind == 9)
            {
                point.visible = InvasionActive();
            }
            else if (point.kind == 1)
            {
                point.visible = sideStage[point.region] == 1;
            }
        }
    }

    std::wstring CampaignWorld::MainInteraction(V3 p) const
    {
        if (InvasionActive() && Length(p - ResolveStand(FinalPortalPosition())) < 4)
        {
            return L"흑무의 왕좌로 이어지는 포털";
        }
        if (int r = StorySiteNear(p); r >= 0)
        {
            return SiteName(r, storyEvidence[r]);
        }
        return {};
    }

    int CampaignWorld::StorySiteNear(V3 position) const
    {
        int region = -1;
        float best = 3.7f;
        for (int r = 0; r < RegionCount; ++r)
        {
            int index = storyEvidence[r];
            if (mainStage[r] != 2 || index >= stories[r].sites)
            {
                continue;
            }
            float distance = Length(position - ResolveStand(Site(r, index)));
            if (distance < best)
            {
                best = distance;
                region = r;
            }
        }
        return region;
    }

    bool CampaignWorld::InteractMain(V3 p)
    {
        auto action = MainInteraction(p);
        if (action.empty())
        {
            return false;
        }
        if (InvasionActive() && Length(p - ResolveStand(FinalPortalPosition())) < 4)
        {
            EnterDungeon(FinalInstance);
            return true;
        }
        int r = StorySiteNear(p);
        if (r < 0)
        {
            return false;
        }
        const auto& s = stories[r];
        trackedQuest = r;
        if (s.task == Task::Hunt || s.task == Task::Defense)
        {
            if (encounterEnemies[r].empty())
            {
                StartEncounter(r);
            }
            return true;
        }
        if (s.task == Task::Decision)
        {
            if (r >= 7)
            {
                Show(action,
                     stories[r].objective,
                     {L"주민들과 기록을 공개한다", L"당사자에게 선택을 맡긴다"},
                     [this, r](int choice)
                     {
                         mainChoice[r] = choice + 1;
                         storyEvidence[r] = 1;
                         mainStage[r] = 3;
                     });
                return true;
            }
            bool water = r == 3;
            Show(action,
                 water ? L"어제의 목소리는 오늘의 질문에 대답하지 못했다. 해온은 돌아갈 길을 "
                         L"원한다. 남겨진 기록을 어떻게 다룰까?"
                       : L"이름과 주소를 모두 공개하면 지원이 빨라지지만 사정까지 드러난다. 누구든 "
                         L"돌아갈 문을 고를 권리는 같다.",
                 water ? std::vector<std::wstring>{L"기록을 남기고 공명을 끈다",
                                                   L"가족에게 기록의 처분을 맡긴다"}
                       : std::vector<std::wstring>{L"본인이 원한 주소만 공개한다",
                                                   L"봉인 장부에 직접 등록한다"},
                 [this, r](int choice)
                 {
                     mainChoice[r] = choice + 1;
                     storyEvidence[r] = 1;
                     mainStage[r] = 3;
                 });
            return true;
        }
        ++storyEvidence[r];
        if (storyEvidence[r] == s.sites)
        {
            mainStage[r] = 3;
        }
        RecordEvent(WorldEventKind::Quest, r, L"현장 확인", action);
        Show(action,
             mainStage[r] == 3
                 ? L"사람들에게 전할 증거를 확보했다. 마을로 돌아가 결과를 이야기하자."
                 : L"표식의 순서가 기록과 일치한다. 다음 위치를 살펴보자.");
        return true;
    }

    void CampaignWorld::StartEncounter(int r)
    {
        V3 center = ResolveStand(Site(r, 0));
        int count = stories[r].task == Task::Defense ? 3 : 4;
        for (int n = 0; n < count; ++n)
        {
            float angle = n * 2 * Pi / count;
            V3 position = ResolveStand(center + V3{std::cos(angle) * 7, 0, std::sin(angle) * 7});
            auto& enemy = scene->Spawn<EnemyActor>(overworld, nextId++, position);
            Configure(enemy, RegionArt(r) * 4 + n, position, r);
            enemy.aggressive = true;
            encounterEnemies[r].push_back(enemy.Id());
        }
        encounterTime[r] = 0;
        RecordEvent(WorldEventKind::Quest, r, L"현장 교전 시작", stories[r].objective);
    }

    bool CampaignWorld::TargetAlive(ActorId id) const
    {
        if (const auto* enemy = dynamic_cast<const EnemyActor*>(scene->Find(id)))
        {
            return enemy->hp > 0 && scene->Active(id);
        }
        return false;
    }

    void CampaignWorld::UpdateStories(float dt)
    {
        for (int r = 0; r < RegionCount; ++r)
        {
            auto& group = encounterEnemies[r];
            if (mainStage[r] != 2 || group.empty() || instance >= 0)
            {
                continue;
            }
            bool defense = stories[r].task == Task::Defense;
            bool nearby = Length(Player().WorldPosition() - ResolveStand(Site(r, 0))) < 20;
            if (defense && nearby && !Player().dead)
            {
                encounterTime[r] += dt;
            }
            if ((!defense && std::none_of(group.begin(),
                                          group.end(),
                                          [this](ActorId id)
                                          {
                                              return TargetAlive(id);
                                          })) ||
                (defense && encounterTime[r] >= 12))
            {
                storyEvidence[r] = 1;
                mainStage[r] = 3;
                group.clear();
                RecordEvent(WorldEventKind::Quest, r, L"현장 목표 완료", stories[r].objective);
                if (persistence)
                {
                    Save();
                }
            }
        }
        if (!invasion && instance < 0 && !dialogOpen && !inventoryOpen && !Player().dead &&
            CompletedTowns() == RegionCount)
        {
            BeginInvasion();
        }
        invasionReveal = std::max(0.f, invasionReveal - dt);
        RefreshStoryPoints();
    }

    void CampaignWorld::BeginInvasion()
    {
        invasion = true;
        questTracking[RegionCount * 2] = true;
        invasionReveal = 5.f;
        RefreshThreatScale();
        RefreshStoryPoints();
        auto position = Player().WorldPosition() + V3{2.2f, 0, -3.5f};
        auto& apparition =
            scene->Spawn<CampaignPoint>(overworld, Region(), 10, ResolveStand(position));
        apparition.visible = true;
        invasionApparition = apparition.Id();
        SpawnInvasionEnemies();
        RecordEvent(
            WorldEventKind::Invasion, FinalRegion, L"아르덴 강림", L"문턱 남쪽에 포털이 열렸다.");
        if (persistence)
        {
            Save();
        }
    }

    void CampaignWorld::SpawnInvasionEnemies()
    {
        for (int r = 0; r < RegionCount; ++r)
        {
            settlementDanger[r] = std::max(4.f, settlementDanger[r]);
            for (int n = 0; n < 3; ++n)
            {
                V3 p = ResolveStand(TownPosition(r) + V3{float(n - 1) * 5, 0, 26});
                auto& e = scene->Spawn<EnemyActor>(overworld, nextId++, p);
                Configure(e, RegionArt(r) * 4 + n, p, r);
                e.aggressive = true;
            }
        }
    }

    V3 CampaignWorld::ObjectivePosition() const
    {
        if (instance >= 0)
        {
            return Boss() ? map->bossRoom : map->start;
        }
        if (InvasionActive())
        {
            return ResolveStand(FinalPortalPosition());
        }
        return MainQuestPosition(TrackedQuest());
    }

    V3 CampaignWorld::MainQuestPosition(int r) const
    {
        const auto& s = stories[r];
        if (mainStage[r] == 2)
        {
            return ResolveStand(Site(r, std::min(storyEvidence[r], s.sites - 1)));
        }
        int town = mainStage[r] == 1 ? s.witnessTown : mainStage[r] == 3 ? s.reportTown : r;
        int role = mainStage[r] == 1 ? s.witnessRole : mainStage[r] == 3 ? s.reportRole : 0;
        if (mainStage[r] == 5)
        {
            float best = 1e10f;
            for (int n = 0; n < RegionCount; ++n)
            {
                V3 d = TownPosition(n) - Player().WorldPosition();
                if (mainStage[n] < 5 && Dot(d, d) < best)
                {
                    town = n;
                    best = Dot(d, d);
                }
            }
        }
        auto* npc = scene->Find(StoryNpc(town, role));
        return npc ? npc->WorldPosition() : TownPosition(town);
    }

    std::wstring CampaignWorld::Objective() const
    {
        if (instance >= 0)
        {
            if (!Boss())
            {
                return L"입구로 돌아가기";
            }
            return std::wstring(InFinalDungeon() ? FinalBossName : Regions()[Region()].boss) +
                   L" 토벌";
        }
        if (InvasionActive())
        {
            return L"문턱 남쪽 옛 봉인지의 포털에 들어간다";
        }
        if (finalDefeated)
        {
            return L"마을로 돌아가 다시 등불을 밝힌다";
        }
        return MainQuestObjective(TrackedQuest());
    }

    std::wstring CampaignWorld::MainQuestObjective(int r) const
    {
        const auto& s = stories[r];
        if (mainStage[r] == 2)
        {
            if (s.task == Task::Defense && !encounterEnemies[r].empty())
            {
                return L"현장 방어 · " + std::to_wstring(int(std::ceil(12.f - encounterTime[r]))) +
                       L"초";
            }
            return s.objective;
        }
        if (mainStage[r] == 5)
        {
            return L"열린 길에서 다른 마을의 이야기를 돕는다";
        }
        int town = mainStage[r] == 1 ? s.witnessTown : mainStage[r] == 3 ? s.reportTown : r;
        int role = mainStage[r] == 1 ? s.witnessRole : mainStage[r] == 3 ? s.reportRole : 0;
        return std::wstring(Regions()[town].name) + L" · " +
               (role == 1 ? Regions()[town].sideNpc : Regions()[town].giver) + L"와 대화";
    }
} // namespace proto
