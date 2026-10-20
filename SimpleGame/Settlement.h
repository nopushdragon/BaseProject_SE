#pragma once
#include <vector>
#include <string>

namespace proto
{
    enum class HouseholdKind
    {
        Core,
        FamilyFour,
        FamilyThree,
        Couple,
        Separated,
        Bereaved,
        Independent,
        Successor
    };

    enum class ResidentTemperament
    {
        Cautious,
        Sociable,
        Artisan,
        Curious,
        FamilyOriented
    };

    struct Household
    {
        int id = 0, region = 0, building = 0, family = 0;
        HouseholdKind kind = HouseholdKind::Independent;
        ResidentTemperament temperament = ResidentTemperament::Cautious;
        double lastMove = -300;
        int moves = 0, reason = 0;
        std::vector<int> members;
    };

    struct ResidentIdentity
    {
        int id = 0, origin = 0, ordinal = 0, household = 0, family = 0, member = 0;
    };

    const wchar_t* HouseholdKindName(HouseholdKind kind);
    const wchar_t* TemperamentName(ResidentTemperament temperament);
    const wchar_t* MigrationReason(int reason);
} // namespace proto
