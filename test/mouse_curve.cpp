#include "../src/mousecurve.h"
constexpr MouseCurve linear{};
constexpr MouseCurve custom{true, {1.5f, 1.5f, 1.0f, 0.5f, 0.5f}};
static_assert(linear.factor(0) == 1 && linear.factor(5000) == 1, "Disabled is linear");
static_assert(custom.factor(0) == 1.5f && custom.factor(100) == 1.5f, "Slow gain");
static_assert(custom.factor(200) == 1.25f, "Linear interpolation");
static_assert(custom.factor(650) == 0.75f, "Middle interpolation");
static_assert(custom.factor(3000) == .5f && custom.factor(9000) == .5f, "Upper plateau");
