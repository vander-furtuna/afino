#include "../../src/application/install_result.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

TEST_CASE("an installation answers success only when every output accepted the engine") {
    CHECK(exitCode({true, 0}) == 0);
    CHECK(exitCode({true, 1}) == 1);  // the app is there, but the output that was asked for refused it
    CHECK(exitCode({false, 0}) == 1);
    CHECK(exitCode({false, 2}) == 1);
    CHECK(exitCode({}) == 1);
}
