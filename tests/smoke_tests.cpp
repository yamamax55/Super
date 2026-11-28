#include "vendor/doctest/doctest.h"
#include "core/game_data.h"

// M0: the test executable links and runs before the logic exists (removed when the first logic tests come).
TEST_CASE("testDataAccessorsFindById") {
    sm::GameData data;
    data.products.push_back(sm::ProductDef{});
    data.products.back().id = "u_001";
    CHECK(data.product("u_001") != nullptr);
    CHECK(data.product("u_999") == nullptr);
}
