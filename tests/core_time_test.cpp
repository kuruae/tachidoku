#include "core/time.hpp"
#include "test_helpers.hpp"

namespace {

void test_from_epoch_ms() {
    CHECK(!core::from_epoch_ms(0).has_value());
    CHECK(!core::from_epoch_ms(-100).has_value());

    auto res = core::from_epoch_ms(1700000000000LL);
    REQUIRE(res.has_value());
    CHECK_EQ(*res, 1700000000);

    auto res2 = core::from_epoch_ms(1726836100965LL);
    REQUIRE(res2.has_value());
    CHECK_EQ(*res2, 1726836100);
}

void test_from_epoch_s() {
    CHECK(!core::from_epoch_s(0).has_value());
    CHECK(!core::from_epoch_s(-50).has_value());

    auto res = core::from_epoch_s(1700000000);
    REQUIRE(res.has_value());
    CHECK_EQ(*res, 1700000000);
}

} // namespace

int main() {
    test_from_epoch_ms();
    test_from_epoch_s();

    if (test::g_failures == 0) {
        std::println("All core_time tests passed!");
    }
    return test::exit_code();
}
