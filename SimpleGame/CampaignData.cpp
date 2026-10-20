#include "stdafx.h"
#include "CampaignData.h"

namespace proto
{
    const std::array<RegionSpec, RegionCount>& Regions()
    {
        static const std::array<RegionSpec, RegionCount> data = {
            {{L"재울",
              L"아직 수프가 끓는 마을",
              L"얼어붙은 벌목길",
              L"버려진 저장고",
              L"흑무의 멧돼지",
              L"한 그릇의 내일",
              L"뒤집힌 식량 수레",
              L"미라",
              L"화덕이 식어 가요. 동쪽 숲에서 식량 수레가 돌아오지 않았어요. 바퀴 자국을 따라가 "
              L"주세요.",
              L"수레에는 약과 봉인 기록이 남아 있다. 저장고에서 짐승의 울음이 들린다. 이 기록을 "
              L"미라에게 가져가자.",
              L"수프를 한 그릇 더 내어 놓을 수 있게 됐어요. 기록에는 수도로 가는 세 봉인이 적혀 "
              L"있어요. 첫 단서는 밀하에 있어요.",
              L"빈 의자",
              L"하나",
              L"새로 태어난 저 아이를 자꾸 동생 이름으로 불렀어요. 숲의 등불 아래 두고 온 목도리를 "
              L"찾아 주시겠어요?",
              L"낡은 목도리",
              L"새 이름을 물어본다",
              L"빈 의자를 함께 남겨 둔다",
              L"그 아이는 유안이라고 불리고 싶대요. 동생을 그리워하면서도 유안을 알아갈 수 "
              L"있겠지요.",
              L"누구에게도 그 자리를 채우라고 하지 않을게요. 오늘은 그 아이를 위한 의자를 하나 더 "
              L"놓겠어요.",
              {.24f, .32f, .28f},
              {.18f, .31f, .28f},
              {.30f, .37f, .35f}},
             {L"밀하",
              L"종소리가 멎은 곡창",
              L"갈대와 바람의 들판",
              L"봉쇄된 제분시설",
              L"굶주린 종지기",
              L"종이 다시 울릴 때",
              L"수로의 배급 장부",
              L"제분사 도윤",
              L"사라진 곡식 때문에 피난민들이 의심받고 있어요. 동쪽 수로의 장부를 봐 주세요. 제가 "
              L"한 일을 숨기지는 않겠어요.",
              L"장부의 수령인은 격리된 병자들이다. 제분사는 그들에게 곡식을 보내고 있었다. 배급을 "
              L"회복하려면 제분시설을 되찾아야 한다.",
              L"이제 병자들의 몫을 숨기지 않겠습니다. 종은 경보 대신 식사를 알릴 거예요. 검은못의 "
              L"기술자들이 첫 봉인을 알고 있어요.",
              L"가장 형편없는 허수아비",
              L"아이 소리",
              L"우리 허수아비는 새들이 쉬어 가요. 그래도 대회에 내고 싶어요! 들판에서 떨어진 "
              L"리본을 찾아 주세요.",
              L"바랜 리본",
              L"새가 쉬는 자리를 만든다",
              L"친구들과 장식을 더한다",
              L"곡식 옆에 작은 새 먹이 자리를 만들었어요. 우리 허수아비도 할 일이 생겼네요!",
              L"누구의 것이 제일 못났는지 모르겠어요. 전부 웃기고 멋져요! 내년에도 같이 만들어요.",
              {.39f, .37f, .20f},
              {.45f, .46f, .20f},
              {.49f, .29f, .17f}},
             {L"검은못",
              L"불꽃 아래 묶인 이름들",
              L"잿빛 채석장",
              L"폐쇄된 하층 광산",
              L"징집관의 갑주",
              L"명령보다 사람",
              L"광산의 동력 설계도",
              L"공방장 연",
              L"첫 봉인은 난방과 공방을 움직입니다. 그냥 끌 수는 없어요. 동쪽 채석장의 대체 동력 "
              L"설계도를 찾아 주세요.",
              L"설계도 사이에 병사 명부가 있다. 전승자의 성향으로 직업을 강요한 기록이다. 광산의 "
              L"갑주가 옛 동원 명령을 지키고 있다.",
              L"새 동력으로 난방이 돌아옵니다. 첫 봉인을 해제했어요. 사람의 성향이 명령서가 "
              L"되어서는 안 되겠지요. 다음 길은 물잠입니다.",
              L"망치가 싫은 대장장이",
              L"요리사 지망생 준",
              L"모두 제가 전생의 장인처럼 살길 바라요. 저는 수프를 만들고 싶어요. 산길의 향초를 "
              L"구해 주실래요?",
              L"산길의 향초",
              L"첫 요리를 주민에게 낸다",
              L"공방에 작은 주방을 연다",
              L"망치 소리 대신 그릇 부딪히는 소리도 좋네요. 오늘은 제 이름으로 만든 요리예요.",
              L"공방 사람들이 점심을 기다려요. 전생의 솜씨가 아니라 지금의 선택으로 도움이 될 수 "
              L"있네요.",
              {.29f, .28f, .27f},
              {.29f, .28f, .22f},
              {.29f, .21f, .19f}},
             {L"물잠",
              L"돌아오지 않는 목소리",
              L"안개 잠긴 습지",
              L"가라앉은 종루",
              L"메아리의 수문장",
              L"대답하지 못하는 노래",
              L"호숫가의 기록 장치",
              L"뱃사공 해온",
              L"밤마다 아들 목소리가 들립니다. 미라도 남편을 들었다지요. 동쪽 호숫가 장치에 지금의 "
              L"일을 물어봐 주세요.",
              L"목소리는 옛 질문만 반복한다. 죽은 뒤의 일에는 대답하지 못한다. 이는 영혼이 아니라 "
              L"봉인시설의 기록이다.",
              L"목소리는 멎었군요. 아직 작별이 쉬워지지는 않네요. 그래도 창문을 열어 보겠습니다. "
              L"두 번째 봉인이 풀렸어요.",
              L"보내지 않은 편지",
              L"편지를 든 세아",
              L"호숫가에 놓친 편지가 있어요. 보내야 할지 아직 모르겠어요. 찾아 주면 그 다음은 같이 "
              L"생각해 주세요.",
              L"봉하지 못한 편지",
              L"지금 살아 있는 이에게 보낸다",
              L"소중히 보관한다",
              L"답장을 재촉하지 않을게요. 당신의 오늘이 어떤지 알고 싶다고 적었어요.",
              L"오늘은 서랍에 둘래요. 언젠가 보내거나 놓아줄 날을 제 마음으로 정하고 싶어요.",
              {.20f, .32f, .33f},
              {.24f, .43f, .39f},
              {.23f, .36f, .41f}},
             {L"백서원",
              L"이름을 지우던 사람들",
              L"무너진 순례길",
              L"봉인된 지하 서고",
              L"이름을 지우는 서기",
              L"지워지지 않는 증언",
              L"불탄 피난 기록",
              L"기록관 서린",
              L"누군가는 위험한 지식을, 누군가는 자기 죄를 태우고 있어요. 순례길에 남은 피난 "
              L"기록을 찾아 주세요.",
              L"아르덴의 장치는 처음에는 새 생명을 숨기는 피난처였다. 그는 사람들이 떠나는 것을 "
              L"막았고, 생명력을 빼앗는 흑무를 알면서도 멈추지 않았다.",
              L"피해자의 이름은 남겼어요. 세 번째 봉인이 풀렸습니다. 마왕의 과거를 이해해도 감금의 "
              L"책임은 없어지지 않아요. 문턱으로 가세요.",
              L"두 개의 묘비",
              L"석공 다온",
              L"한 삶과 그 삶에서 태어난 사람을 같은 이름으로 새기라네요. 순례길의 두 이름표를 "
              L"찾아 주시겠어요?",
              L"서로 다른 이름표",
              L"두 사람의 이름을 따로 새긴다",
              L"이어진 삶을 나란히 기록한다",
              L"이름도 삶도 둘입니다. 누구도 다른 사람의 기억 속에만 갇히지 않게 새기겠어요.",
              L"이어졌다는 사실과 서로 다른 사람이라는 사실을 함께 남기겠습니다.",
              {.34f, .34f, .37f},
              {.30f, .31f, .38f},
              {.37f, .34f, .42f}},
             {L"문턱",
              L"마지막 원정의 등불",
              L"수도 외곽 대피로",
              L"고요한 왕좌",
              L"마왕 아르덴",
              L"문을 여는 사람들",
              L"시민의 대피 경로",
              L"로엔",
              L"세 봉인이 풀렸어. 하지만 장치부터 부수면 시민이 위험해. 동쪽 대피로를 확보한 뒤 "
              L"함께 왕좌로 가자.",
              L"대피로가 확보됐다. 시민이 빠져나갈 길을 남긴 채 마왕을 쓰러뜨릴 수 있다. 로엔에게 "
              L"준비가 끝났음을 알리자.",
              L"장치가 멎었어. 사람들은 스스로 문을 나서고 있어. 흑무가 모두 걷히려면 시간이 "
              L"필요하지만, 내일을 정할 자유는 돌아왔어. 동쪽 새벽터에서 돌아갈 집을 함께 세우자.",
              L"원정 전날의 식탁",
              L"보급관 은",
              L"마을마다 다른 음식을 가져왔어요. 길가 수레에 놓친 식기를 찾아 주면 오늘은 모두 한 "
              L"식탁에 앉을 수 있겠죠.",
              L"여섯 마을의 식기",
              L"음식을 함께 나눈다",
              L"부상자에게 먼저 전한다",
              L"어느 수프가 더 맛있는지 다투다가 전부 웃었어요. 내일도 이 식탁에 함께 앉아요.",
              L"여기 오지 못한 사람도 같은 저녁을 먹었어요. 돌아갈 곳이 있다는 건 이런 "
              L"기분이겠지요.",
              {.29f, .32f, .30f},
              {.24f, .34f, .27f},
              {.37f, .29f, .22f}},
             {L"새벽터",
              L"떠날 자유와 돌아올 집",
              L"다시 싹트는 개간지",
              L"옛 격리 수문",
              L"명령에 남은 파수병",
              L"돌아갈 주소",
              L"개간지의 주거 명부",
              L"정착관 나래",
              L"마왕은 쓰러졌지만 옛 수문은 아직 주민을 가두고 있어요. 동쪽 개간지에서 집을 "
              L"되찾으려는 사람들의 명부를 찾아 주세요.",
              L"명부에는 가족과 살 사람, 홀로 살 사람의 희망이 각각 적혀 있다. 옛 파수병은 "
              L"주인을 잃은 격리 명령을 반복한다. 새 명부를 나래에게 전하자.",
              L"수문이 열렸어요. 누구와 살지, 어디로 떠날지는 각자의 선택이에요. 전송석에는 "
              L"돌아갈 주소를 남겼어요. 우리에게는 이제 지켜 갈 일상이 있어요.",
              L"한 지붕, 다른 문",
              L"목수 시루",
              L"가족을 사랑하지만 따로 살기로 했어요. 개간지에 두고 온 문패를 찾아 주시겠어요?",
              L"새집의 문패",
              L"혼자 살 집의 문에 건다",
              L"가족과 새집의 저녁을 나눈다",
              L"혼자 사는 일이 혼자 남겨지는 일은 아니겠지요. 제 문을 제 손으로 열어 볼게요.",
              L"식사가 끝나면 각자의 집으로 돌아가요. 다음에 만날 약속도 우리 스스로 정했어요.",
              {.32f, .39f, .29f},
              {.32f, .45f, .30f},
              {.39f, .35f, .26f}}}};
        return data;
    }

    static std::vector<HouseSpec> BuildVillage(int region)
    {
        std::vector<HouseSpec> houses = {
            {{8, 0, -13}, 6, 5, 3, 0},
            {{-11, 0, 12}, 5, 4, 3, 1},
            {{region == 1 || region == 3 ? 34.f : 20.f, 0, 17}, 6, 5, 3, 2}};
        for (size_t i = 0; i < houses.size(); ++i)
        {
            houses[i].variant = int(i % 3);
        }
        // Streets stay open through the centre; outlying homes dissolve into the field.
        int placed = 0;
        for (int attempt = 0; attempt < 12000 && houses.size() < HomesPerTown; ++attempt)
        {
            int n = placed;
            auto h = Hash(attempt, region, 701);
            // Irregular blocks follow bent lanes; different settlement sizes remain reproducible.
            V3 p{float(int(h % 139) - 69), 0, float(int((h >> 9) % 143) - 71)};
            HouseSpec candidate{p, 5.f + n % 3, 4.f + n % 2, 3.f + (region == 2 ? 2 : n % 2)};
            candidate.variant = int(houses.size() % 3);
            bool wet = false;
            for (float x = -candidate.width * .5f - 2; x <= candidate.width * .5f + 2; x += 1)
            {
                for (float z = -candidate.depth * .5f - 2; z <= candidate.depth * .5f + 2; z += 1)
                {
                    wet = wet || TownWater(TownPosition(region) + p + V3{x, 0, z});
                }
            }
            if (Dot(p - (WaystonePosition(region) - TownPosition(region)),
                    p - (WaystonePosition(region) - TownPosition(region))) < 100 ||
                wet ||
                TrailDistance(TownPosition(region) + p) <
                    std::max(candidate.width, candidate.depth) * .5f + 4.f)
            {
                continue;
            }
            bool overlaps = false;
            for (const auto& other : houses)
            {
                overlaps = overlaps || (std::abs(p.x - other.position.x) <
                                            (candidate.width + other.width) * .5f + 3.f &&
                                        std::abs(p.z - other.position.z) <
                                            (candidate.depth + other.depth) * .5f + 5.f);
                auto screenBounds = [](const HouseSpec& house)
                {
                    // Conservative envelope of the three sprite shapes in the fixed game camera.
                    const float aspect[] = {.98f, 1.48f, .78f};
                    float bottom = -.628f * (house.position.z + house.depth * .5f);
                    return std::pair<float, float>{
                        bottom, bottom + (house.width + 1) * aspect[house.variant]};
                };
                auto aBounds = screenBounds(candidate), bBounds = screenBounds(other);
                overlaps = overlaps || (std::abs(p.x - other.position.x) <
                                            (candidate.width + other.width) * .5f + 2.f &&
                                        aBounds.first < bBounds.second + 1 &&
                                        bBounds.first < aBounds.second + 1);
            }
            if (!overlaps)
            {
                houses.push_back(candidate);
                ++placed;
            }
        }
        for (size_t i = 0; i < houses.size(); ++i)
        {
            houses[i].variant = int(i % 3);
        }
        return houses;
    }

    const std::vector<HouseSpec>& VillageBuildings(int region)
    {
        static const auto buildings = []
        {
            std::array<std::vector<HouseSpec>, RegionCount> result;
            for (int r = 0; r < RegionCount; ++r)
            {
                result[r] = BuildVillage(r);
            }
            return result;
        }();
        return buildings.at(region);
    }

    bool BuildingFootprint(V3 p, int region)
    {
        V3 local = p - TownPosition(region);
        for (const auto& house : VillageBuildings(region))
        {
            if (std::abs(local.x - house.position.x) < house.width * .5f + .4f &&
                std::abs(local.z - house.position.z) < house.depth * .5f + .4f)
            {
                return true;
            }
        }
        return false;
    }

    bool BuildingClearance(V3 p, int region)
    {
        V3 local = p - TownPosition(region);
        for (const auto& house : VillageBuildings(region))
        {
            V3 d = local - house.position;
            // Include canopy/rock radius, the backward-leaning sprite and a clear doorway approach.
            if (std::abs(d.x) < house.width * .5f + 3.f && d.z > -house.depth * .5f - 4.f &&
                d.z < house.depth * .5f + 4.f)
            {
                return true;
            }
        }
        return false;
    }

    float RoadZ(float x)
    {
        return 18.f * std::sin((x + RegionSpacing * (RegionCount - 1) * .5f) * Pi / RegionSpacing);
    }

    V3 GatePosition(int r)
    {
        float x = TownPosition(r).x + RegionSpacing * .5f;
        return {x, 0, RoadZ(x)};
    }

    float RidgeX(int r, float z)
    {
        auto gate = GatePosition(r);
        return gate.x + 6.f * std::sin((z - gate.z) * .04f);
    }

    float VillageBlend(V3 p, int r)
    {
        V3 d = p - TownPosition(r);
        float radius = 33.f + 6.f * std::sin(std::atan2(d.z, d.x) * 3 + r);
        return std::clamp((radius + 14.f - std::sqrt(Dot(d, d))) / 28.f, 0.f, 1.f);
    }

    std::array<V3, 7> VillageLane(int r)
    {
        const float shift = (r - 2) * 3.f;
        return {{{-14 + shift, 0, -116},
                 {-14 + shift, 0, -48},
                 {-26 + shift, 0, -22},
                 {0, 0, 0},
                 {12 + shift, 0, 24},
                 {-6 + shift, 0, 51},
                 {-6 + shift, 0, 116}}};
    }

    bool TownWater(V3 p)
    {
        int r = RegionAt(p.x);
        if (r != 1 && r != 3)
        {
            return false;
        }
        auto d = p - TownPosition(r);
        return std::abs(d.z) < 64 && std::abs(d.x - (19 + 4 * std::sin(d.z * .06f + r))) < 2.6f;
    }

    float TrailDistance(V3 p)
    {
        int r = RegionAt(p.x);
        auto town = TownPosition(r);
        float distance = std::abs(p.z - RoadZ(p.x));
        auto segment = [&](V3 a, V3 b)
        {
            V3 d = b - a;
            float t = std::clamp(Dot(p - a, d) / Dot(d, d), 0.f, 1.f);
            V3 delta = p - (a + d * t);
            distance = std::min(distance, std::sqrt(Dot(delta, delta)));
        };
        segment(town + V3{40, 0, RoadZ(town.x + 40)}, CluePosition(r));
        segment(CluePosition(r), EntrancePosition(r));
        segment(town + V3{-40, 0, RoadZ(town.x - 40)}, SidePosition(r));
        const auto lane = VillageLane(r);
        for (size_t i = 1; i < lane.size(); ++i)
        {
            segment(town + lane[i - 1], town + lane[i]);
        }
        segment(town + lane[2], town + V3{-62, 0, -28.f + r * 3});
        segment(town + lane[4], town + V3{63, 0, 38.f - r * 2});
        return distance;
    }

    V3 TownPosition(int r)
    {
        return {RegionSpacing * (r - (RegionCount - 1) * .5f), 0, 0};
    }

    V3 WaystonePosition(int r)
    {
        return TownPosition(r) + V3{-14, 0, -4};
    }

    int RegionArt(int r)
    {
        // The rebuilding settlement reuses the woodland assets with its own regional palette.
        return r % RegionArtCount;
    }

    V3 CluePosition(int r)
    {
        return TownPosition(r) + V3{62, 0, -30};
    }

    V3 EntrancePosition(int r)
    {
        return TownPosition(r) + V3{104, 0, -46};
    }

    V3 SidePosition(int r)
    {
        return TownPosition(r) + V3{-54, 0, 42};
    }

    int RegionAt(float x)
    {
        return std::clamp(
            int(std::floor((x + WorldHalfWidth) / RegionSpacing)), 0, RegionCount - 1);
    }

    const wchar_t* MonsterName(int kind)
    {
        static const wchar_t* names[] = {
            L"서리 늑대",     L"가시 멧돼지", L"벌목 거미", L"썩은 그루터기", L"곡식 까마귀",
            L"바늘 허수아비", L"수로 쥐",     L"갈대 나방", L"광산 전갈",     L"잿불 골렘",
            L"녹슨 파수병",   L"연기 박쥐",   L"늪 개구리", L"진흙 게",       L"물풀 망령",
            L"호수 뱀",       L"먹물 나방",   L"서고 인형", L"묘지 사냥개",   L"유리 눈 거미",
            L"흑무 기사",     L"사슬 짐승",   L"검은 날개", L"왕좌의 잔영"};
        return kind < 24 ? names[std::clamp(kind, 0, 23)]
                         : Regions()[std::clamp(kind - 24, 0, 5)].boss;
    }
} // namespace proto
