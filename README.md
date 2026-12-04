# linqxx

linqxx is a header-only C++ library for LINQ-style queries. Include `linqxx.h`
and use `linqxx::from(range)` to build a lazy C++20 query. Chain `where` to filter
elements, `select` to transform them, and `take` to limit the result. Iterate
with a range-based `for` or collect the results with `to_vector()`.

## Example

```cpp
#include <iostream>
#include <vector>
#include "linqxx.h"

int main() {
    const std::vector<int> numbers{1, 2, 3, 4, 6};
    auto query = linqxx::from(numbers)
        .where([](int n) { return n % 2 == 0; })
        .select([](int n) { return n * n; })
        .take(2);

    auto squares = query.to_vector(); // std::vector<int>
    std::cout << squares[0] << ' ' << squares[1] << '\n'; // 4 16
}
```

Predicates and selectors run during traversal. `take(0)` leaves the source
untouched, and `take(n)` stops after the nth result. A query borrows an lvalue
range, which must outlive the query, and owns a container passed as an rvalue.
Views such as `std::span` still borrow their underlying data. Queries over
multipass sources such as vectors can be traversed repeatedly. Queries over
single-pass sources such as streams consume input as they advance. Use
`std::move(query)` to add another operation to a named query that owns a container.

The original `from(&container)` and `from(boost::shared_ptr<T>)` overloads still
return eager `DataSet` objects with `where`, `select<T>` (or `map<T>`), `count()`,
and `get()`.

## Build and test

The lazy API and test suite require a C++20 compiler and standard library with
C++20 ranges support. The library needs the Boost headers. Building the tests
also requires CMake 3.16 or newer and GoogleTest. The build expects the compiler to find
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

If GoogleTest ships `gtest_main` and `gtest` as separate libraries, add
`-DCMAKE_CXX_STANDARD_LIBRARIES=-lgtest` to the configure command so the
linker can resolve the test assertions.
