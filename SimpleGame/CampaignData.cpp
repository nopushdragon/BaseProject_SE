#include "stdafx.h"
#include "CampaignData.h"

namespace proto
{
    const std::array<RegionSpec, RegionCount>& Regions()
    {
        static const auto data = []
        {
            std::array<RegionSpec, RegionCount> result = {
                {{L"재울",
                  L"아직 수프가 끓는 마을",
                  L"얼어붙은 벌목길",
                  L"버려진 저장고",
                  L"흑무의 멧돼지",
                  L"한 그릇의 내일",
                  L"미라",
                  L"빈 의자",
                  L"하나",
                  L"새로 태어난 저 아이를 자꾸 동생 이름으로 불렀어요. 숲의 등불 아래 두고 온 "
                  L"목도리를 "
                  L"찾아 주시겠어요?",
                  L"낡은 목도리",
                  L"새 이름을 물어본다",
                  L"빈 의자를 함께 남겨 둔다",
                  L"그 아이는 유안이라고 불리고 싶대요. 동생을 그리워하면서도 유안을 알아갈 수 "
                  L"있겠지요.",
                  L"누구에게도 그 자리를 채우라고 하지 않을게요. 오늘은 그 아이를 위한 의자를 하나 "
                  L"더 "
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
                  L"제분사 도윤",
                  L"가장 형편없는 허수아비",
                  L"아이 소리",
                  L"우리 허수아비는 새들이 쉬어 가요. 그래도 대회에 내고 싶어요! 들판에서 떨어진 "
                  L"리본을 찾아 주세요.",
                  L"바랜 리본",
                  L"새가 쉬는 자리를 만든다",
                  L"친구들과 장식을 더한다",
                  L"곡식 옆에 작은 새 먹이 자리를 만들었어요. 우리 허수아비도 할 일이 생겼네요!",
                  L"누구의 것이 제일 못났는지 모르겠어요. 전부 웃기고 멋져요! 내년에도 같이 "
                  L"만들어요.",
                  {.39f, .37f, .20f},
                  {.45f, .46f, .20f},
                  {.49f, .29f, .17f}},
                 {L"검은못",
                  L"불꽃 아래 묶인 이름들",
                  L"잿빛 채석장",
                  L"폐쇄된 하층 광산",
                  L"징집관의 갑주",
                  L"명령보다 사람",
                  L"공방장 연",
                  L"망치가 싫은 대장장이",
                  L"요리사 지망생 준",
                  L"모두 제가 전생의 장인처럼 살길 바라요. 저는 수프를 만들고 싶어요. 산길의 "
                  L"향초를 "
                  L"구해 주실래요?",
                  L"산길의 향초",
                  L"첫 요리를 주민에게 낸다",
                  L"공방에 작은 주방을 연다",
                  L"망치 소리 대신 그릇 부딪히는 소리도 좋네요. 오늘은 제 이름으로 만든 요리예요.",
                  L"공방 사람들이 점심을 기다려요. 전생의 솜씨가 아니라 지금의 선택으로 도움이 될 "
                  L"수 "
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
                  L"뱃사공 해온",
                  L"보내지 않은 편지",
                  L"편지를 든 세아",
                  L"호숫가에 놓친 편지가 있어요. 보내야 할지 아직 모르겠어요. 찾아 주면 그 다음은 "
                  L"같이 "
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
                  L"기록관 서린",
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
                  L"버려진 관문 지하실",
                  L"관문의 철갑 망령",
                  L"문을 여는 사람들",
                  L"로엔",
                  L"원정 전날의 식탁",
                  L"보급관 은",
                  L"마을마다 다른 음식을 가져왔어요. 길가 수레에 놓친 식기를 찾아 주면 오늘은 모두 "
                  L"한 "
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
                  L"정착관 나래",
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
            static const wchar_t* additions[][9] = {{L"솔바람",
                                                     L"폭풍 뒤의 숲 초소",
                                                     L"쓰러진 송림길",
                                                     L"폭풍의 뿌리굴",
                                                     L"숲의 포효",
                                                     L"바람이 지나간 자리",
                                                     L"숲지기 가온",
                                                     L"다시 묶은 그네",
                                                     L"나무꾼 초아"},
                                                    {L"돌여울",
                                                     L"강을 사이에 둔 시장",
                                                     L"무너진 도하로",
                                                     L"범람한 교각",
                                                     L"수문 파괴자",
                                                     L"건너편의 약속",
                                                     L"도하장 우림",
                                                     L"마지막 노삿대",
                                                     L"사공 아람"},
                                                    {L"붉은재",
                                                     L"꺼지지 않는 도공의 불",
                                                     L"재가 쌓인 언덕",
                                                     L"옛 가마터",
                                                     L"재의 파수꾼",
                                                     L"사람을 위한 불",
                                                     L"도공 다림",
                                                     L"금 간 찻잔",
                                                     L"견습 소예"},
                                                    {L"안개섬",
                                                     L"고립된 호수 마을",
                                                     L"물안개 나루",
                                                     L"침수된 등대",
                                                     L"안개의 심장",
                                                     L"길을 밝히는 신호",
                                                     L"등대지기 해준",
                                                     L"돌아올 배",
                                                     L"선원 나윤"},
                                                    {L"별서리",
                                                     L"겨울을 버티는 관측소",
                                                     L"서리 고원길",
                                                     L"얼어붙은 천문대",
                                                     L"별빛을 삼킨 짐승",
                                                     L"별이 없는 밤에도",
                                                     L"관측관 별하",
                                                     L"작은 담요",
                                                     L"재봉사 유림"},
                                                    {L"푸른문",
                                                     L"망명자를 맞는 관문",
                                                     L"푸른 성벽 바깥",
                                                     L"버려진 검문소",
                                                     L"망명의 그림자",
                                                     L"열린 문 앞에서",
                                                     L"문지기 태림",
                                                     L"남겨진 신발",
                                                     L"길손 아온"},
                                                    {L"고요숲",
                                                     L"말없이 상처를 돌보는 숲",
                                                     L"치유의 약초길",
                                                     L"버려진 요양원",
                                                     L"가시의 주인",
                                                     L"침묵 속의 대답",
                                                     L"치유사 온새",
                                                     L"약초 바구니",
                                                     L"약사 세림"},
                                                    {L"은모래",
                                                     L"바람에 덮인 상단의 쉼터",
                                                     L"은빛 모랫길",
                                                     L"매몰된 수레창고",
                                                     L"모래 사냥꾼",
                                                     L"다시 모이는 상단",
                                                     L"상단주 도겸",
                                                     L"여행자의 지도",
                                                     L"지도사 로아"},
                                                    {L"해울",
                                                     L"부서진 제방의 어촌",
                                                     L"소금 바람 해안",
                                                     L"폐쇄된 방파제",
                                                     L"심해의 갑주",
                                                     L"파도를 견디는 집",
                                                     L"어촌장 바름",
                                                     L"조개 목걸이",
                                                     L"어부 해나"},
                                                    {L"이슬골",
                                                     L"나눔이 끊긴 약초 마을",
                                                     L"이슬 골짜기",
                                                     L"봉인된 온실",
                                                     L"독안개의 수호자",
                                                     L"상처를 나누는 법",
                                                     L"원예사 이솔",
                                                     L"씨앗 한 줌",
                                                     L"정원사 새린"},
                                                    {L"노을성",
                                                     L"성벽 안팎이 갈린 영지",
                                                     L"노을 언덕길",
                                                     L"버려진 성채",
                                                     L"쇠사슬의 영주",
                                                     L"성문 너머의 사람들",
                                                     L"수비대장 라움",
                                                     L"찢어진 깃발",
                                                     L"전령 아서"},
                                                    {L"새빛항",
                                                     L"먼 길의 끝에서 다시 만나는 항구",
                                                     L"긴 귀환로",
                                                     L"폐항의 등대",
                                                     L"검은 돛의 망령",
                                                     L"돌아오는 불빛",
                                                     L"항만장 여명",
                                                     L"빈 여행 가방",
                                                     L"여행자 이든"}};
            for (int i = 0; i < 12; ++i)
            {
                int r = 7 + i;
                result[r] = result[i % 6];
                const auto& a = additions[i];
                result[r].name = a[0];
                result[r].mood = a[1];
                result[r].field = a[2];
                result[r].dungeon = a[3];
                result[r].boss = a[4];
                result[r].quest = a[5];
                result[r].giver = a[6];
                result[r].sideName = a[7];
                result[r].sideNpc = a[8];
                result[r].sideRequest =
                    L"길을 되찾아도 혼자서는 일상을 되찾기 어려워요. 마을 밖 쉼터에 두고 온 물건을 "
                    L"찾아 주시겠어요? 돌아온 뒤 어떻게 나눌지도 함께 정하고 싶어요.";
                result[r].sideItem = L"쉼터에 남겨진 소지품";
                result[r].choiceA = L"이웃과 함께 나눈다";
                result[r].choiceB = L"주인에게 직접 돌려준다";
                result[r].responseA = L"나눠 가진 작은 물건 덕분에 서로의 이름을 기억하게 됐어요.";
                result[r].responseB =
                    L"제 물건을 알아봐 주는 사람이 있네요. 다음 길손에게는 제가 손을 내밀게요.";
            }
            return result;
        }();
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

    const std::vector<std::pair<int, int>>& VillageRoads()
    {
        static const auto roads = []
        {
            std::vector<std::pair<int, int>> result;
            for (int i = 0; i < 6; ++i)
            {
                result.push_back({0, 1 + i});
                result.push_back({1 + i, 1 + (i + 1) % 6});
                result.push_back({1 + i, 7 + i * 2});
                result.push_back({1 + i, 8 + i * 2});
            }
            for (int i = 0; i < 12; ++i)
            {
                result.push_back({7 + i, 7 + (i + 1) % 12});
            }
            return result;
        }();
        return roads;
    }

    V3 FinalPortalPosition()
    {
        return TownPosition(FinalRegion) + V3{0, 0, 74};
    }

    float VillageBlend(V3 p, int r)
    {
        V3 d = p - TownPosition(r);
        float radius = 33.f + 6.f * std::sin(std::atan2(d.z, d.x) * 3 + r);
        return std::clamp((radius + 14.f - std::sqrt(Dot(d, d))) / 28.f, 0.f, 1.f);
    }

    std::array<V3, 7> VillageLane(int r)
    {
        const float shift = (r % 7 - 2) * 3.f;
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
        int r = RegionAt(p);
        if (r != 1 && r != 3)
        {
            return false;
        }
        auto d = p - TownPosition(r);
        return std::abs(d.z) < 64 && std::abs(d.x - (19 + 4 * std::sin(d.z * .06f + r))) < 2.6f;
    }

    float TrailDistance(V3 p)
    {
        int r = RegionAt(p);
        V3 town = TownPosition(r);
        float distanceSquared = 1e10f;
        auto segment = [&](V3 a, V3 b)
        {
            V3 d = b - a;
            float t = std::clamp(Dot(p - a, d) / Dot(d, d), 0.f, 1.f);
            V3 delta = p - (a + d * t);
            distanceSquared = std::min(distanceSquared, Dot(delta, delta));
        };
        for (const auto& road : VillageRoads())
        {
            segment(TownPosition(road.first), TownPosition(road.second));
        }
        segment(town, CluePosition(r));
        segment(town, EntrancePosition(r));
        segment(town, SidePosition(r));
        if (r == FinalRegion)
        {
            segment(town, FinalPortalPosition());
        }
        const auto lane = VillageLane(r);
        for (size_t i = 1; i < lane.size(); ++i)
        {
            segment(town + lane[i - 1], town + lane[i]);
        }
        return std::sqrt(distanceSquared);
    }

    V3 TownPosition(int r)
    {
        static const V3 towns[7] = {{0, 0, 0},
                                    {-228, 0, -145},
                                    {0, 0, -264},
                                    {228, 0, -145},
                                    {228, 0, 145},
                                    {0, 0, 264},
                                    {-228, 0, 145}};
        if (r < 7)
        {
            return towns[r];
        }
        float angle = (-150.f + (r - 7) * 30.f) * Pi / 180.f;
        return {600.f * std::cos(angle), 0, 600.f * std::sin(angle)};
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
        static const V3 offsets[7] = {{45, 0, -39},
                                      {-36, 0, 47},
                                      {7, 0, -61},
                                      {37, 0, 37},
                                      {-49, 0, -27},
                                      {-48, 0, 34},
                                      {-17, 0, -57}};
        return TownPosition(r) + offsets[r % 7];
    }

    V3 EntrancePosition(int r)
    {
        static const V3 offsets[7] = {{82, 0, -54},
                                      {-80, 0, -43},
                                      {60, 0, -82},
                                      {75, 0, -48},
                                      {78, 0, 64},
                                      {79, 0, 46},
                                      {-78, 0, 48}};
        return TownPosition(r) + offsets[r % 7];
    }

    V3 SidePosition(int r)
    {
        return TownPosition(r) + V3{-54, 0, 42};
    }

    int RegionAt(V3 position)
    {
        int nearest = 0;
        float best = 1e10f;
        for (int r = 0; r < RegionCount; ++r)
        {
            auto delta = position - TownPosition(r);
            float distance = Dot(delta, delta);
            if (distance < best)
            {
                nearest = r;
                best = distance;
            }
        }
        return nearest;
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
