// SPDX-License-Identifier: AGPL-3.0-or-later

#include "app/AddTrackPanel.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <vector>

namespace daw::test {

TEST_CASE("Mono offers every input and stereo every pair from the first", "[app][mixer]") {
    CHECK(inputChoices(5, 1) == std::vector<int>{0, 1, 2, 3, 4});
    CHECK(inputChoices(5, 2) == std::vector<int>{0, 2});
    CHECK(inputChoices(1, 2).empty());
}

TEST_CASE("A new track starts on the first free input", "[app][mixer]") {
    CHECK(firstFreeInput(4, 1, {0, 1}) == 2);
    CHECK(firstFreeInput(4, 2, {1}) == 2);
    CHECK(firstFreeInput(4, 1, {0, 1, 2, 3}) == 0);
    CHECK(!firstFreeInput(0, 1, {}).has_value());
}

} // namespace daw::test
