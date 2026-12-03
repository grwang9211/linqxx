# linqxx

linqxx is a header-only C++ library for LINQ-style queries on containers. Include
`linqxx.h` and use `linqxx::from` to wrap a container. Chain `where` to filter
elements and `select` (also called `map`) to transform them. Call `count()` for
the number of elements or `get()` to access the underlying container.

## Example

This example filters a vector to keep even numbers, then squares them.
`select<int>()` stores the results in a new vector.

```cpp
#include <iostream>
#include <vector>
#include "linqxx.h"

bool is_even(int n) { return n % 2 == 0; }
int square(int n) { return n * n; }

int main() {
    std::vector<int> numbers;
    numbers.push_back(1);
    numbers.push_back(2);
    numbers.push_back(4);

    boost::shared_ptr<std::vector<int> > squares =
        linqxx::from(&numbers).where(is_even).select<int>(square).get();
    std::cout << (*squares)[0] << ' ' << (*squares)[1] << '\n'; // 4 16
}
```

## Build and test

The library needs the Boost headers. Building the tests also requires a C++
compiler, CMake, and GoogleTest. The build expects the compiler to find
`boost/...` and `gtest/gtest.h`, and the linker to find `gtest_main`.
If those dependencies are outside the default search paths, supply their
include and library paths through `CMAKE_CXX_FLAGS` and
`CMAKE_EXE_LINKER_FLAGS` when configuring.

From the repository root, run:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

With CMake 4, add `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` to the configure
command to use the repository's legacy CMake configuration.

If GoogleTest ships `gtest_main` and `gtest` as separate libraries, add
`-DCMAKE_CXX_STANDARD_LIBRARIES=-lgtest` to the configure command so the
linker can resolve the test assertions.
