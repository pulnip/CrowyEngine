#include <span>

#include "Cost.hpp"

namespace Crowy
{
    int sumOf(std::span<const int> values, int start) LINEAR_IN(values);

    // expected-error@+1 {{use of undeclared identifier 'valeus'}}
    int maxOf(std::span<const int> values, int start) LINEAR_IN(valeus);
}
