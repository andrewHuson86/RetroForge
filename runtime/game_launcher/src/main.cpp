#include <retroforge/core/version.hpp>
#include <retroforge/engine/identity.hpp>
#include <iostream>
int main()
{
 std::cout << retroforge::engine::identity() << " v" << retroforge::core::version() << " - foundation build" << '\n';
 return 0;
}
