#pragma once

// time complexity
#define CROWY_COST(power) __attribute__((annotate("cost:" power)))
#define CROWY_COST_IN(power, ...)                                              \
    __attribute__((                                                            \
        annotate("cost:" power ":" #__VA_ARGS__),                              \
        diagnose_if(!requires { (__VA_ARGS__); }, "", "warning")               \
    ))

#define LOGARITHMIC CROWY_COST("logarithmic")
#define LINEAR CROWY_COST("linear")
#define QUADRATIC CROWY_COST("quadratic")
#define CUBIC CROWY_COST("cubic")

#define LOGARITHMIC_IN(name) CROWY_COST_IN("logarithmic", name)
#define LINEAR_IN(name) CROWY_COST_IN("linear", name)
#define QUADRATIC_IN(...) CROWY_COST_IN("quadratic", __VA_ARGS__)
#define CUBIC_IN(...) CROWY_COST_IN("cubic", __VA_ARGS__)
