#include <algorithm>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <boost/lambda/lambda.hpp>
#include <gtest/gtest.h>

#include "linqxx.h"

namespace linqxx {
namespace {

using namespace std;
using boost::lambda::_1;

struct Person {
    string name;
    int age;
    Person(const string& aName, int anAge) : name(aName), age(anAge) {}
};

class LinqxxTest : public testing::Test {
  protected:
    virtual void SetUp() {
        guests_.reset(new vector<Person>());
        guests_->push_back(Person("John", 32));
        guests_->push_back(Person("Mike", 28));
        guests_->push_back(Person("Eliz", 27));
    }

    shared_ptr<vector<Person> > guests_;
};

TEST_F(LinqxxTest, Count) {
    EXPECT_EQ(3, from(guests_).count());
}

TEST_F(LinqxxTest, Where) {
    EXPECT_EQ(1, from(guests_).where(&_1 ->* &Person::age > 30).count());
}

TEST_F(LinqxxTest, Select) {
    EXPECT_EQ(3, from(guests_).select<int>(&_1 ->* &Person::age).count());
    shared_ptr<vector<int> > results =
            from(guests_)
            .select<int>(&_1 ->* &Person::age)
            .get();
    EXPECT_EQ(3, results->size());
    EXPECT_EQ(32, (*results)[0]);
}

TEST_F(LinqxxTest, Map) {
    EXPECT_EQ(3, from(guests_).map<int>(&_1 ->* &Person::age).count());
}

TEST_F(LinqxxTest, NonOwningInitialization) {
    vector<Person> people;
    people.push_back(Person("Joe", 20));
    EXPECT_EQ(1, from(&people).map<int>(&_1 ->* &Person::age).count());
}

TEST_F(LinqxxTest, Insert) {
    guests_->push_back(Person("joe", 18));
    DataSet<vector<Person> > results =
            insert(
                    from(guests_)
                    .where(&_1 ->* &Person::age > 30)
                   )
            .into(
                    from(guests_).where(&_1 ->* &Person::name == "joe"));
    EXPECT_EQ(2, results.count());

    shared_ptr<vector<int> > ages =
            results
            .select<int>(&_1 ->* &Person::age)
            .get();
    EXPECT_EQ(1, count(ages->begin(), ages->end(), 32));
    EXPECT_EQ(1, count(ages->begin(), ages->end(), 18));
}

TEST(LazyQueryTest, BorrowsLvaluesAndIteratesRepeatedly) {
    vector<int> numbers{1, 2, 3};
    auto evens = from(numbers).where([](int n) { return n % 2 == 0; });
    auto labels = evens.select([](int n) { return to_string(n); });
    numbers.push_back(4);

    vector<string> first_pass;
    for (const auto& label : labels) {
        first_pass.push_back(label);
    }
    EXPECT_EQ((vector<string>{"2", "4"}), first_pass);
    EXPECT_EQ(first_pass, labels.to_vector());
    EXPECT_EQ((vector<int>{2, 4}), evens.to_vector());
}

TEST(LazyQueryTest, OwnsMovedContainers) {
    auto query = [] {
        vector<unique_ptr<int>> numbers;
        numbers.push_back(make_unique<int>(7));
        numbers.push_back(make_unique<int>(9));
        auto source = from(std::move(numbers));
        return std::move(source).select([](const auto& n) { return *n; });
    }();

    EXPECT_EQ((vector<int>{7, 9}), query.to_vector());
    EXPECT_EQ((vector<int>{7, 9}), query.to_vector());
    EXPECT_EQ((vector<int>{3, 4}), from(vector<int>{3, 4}).to_vector());
}

TEST(LazyQueryTest, AcceptsConstContainersAndArrays) {
    const vector<Person> people{{"Joe", 20}, {"Sam", 30}};
    auto ages = from(people).select(&Person::age).take(5);
    EXPECT_EQ((vector<int>{20, 30}), ages.to_vector());
    EXPECT_EQ((vector<int>{20, 30}), ages.to_vector());

    const int numbers[]{1, 2, 3};
    EXPECT_EQ((vector<int>{1, 2}), from(numbers).take(2).to_vector());
}

TEST(LazyQueryTest, DefersWorkAndStopsAtTheLastRequestedMatch) {
    vector<int> tested;
    vector<int> transformed;
    auto query = from(vector<int>{1, 2, 3, 4, 5, 6})
        .where([&](int n) {
            tested.push_back(n);
            return n % 2 == 0;
        })
        .take(2)
        .select([&](int n) {
            transformed.push_back(n);
            return n * n;
        });

    EXPECT_TRUE(tested.empty());
    EXPECT_TRUE(transformed.empty());
    EXPECT_EQ((vector<int>{4, 16}), query.to_vector());
    EXPECT_EQ((vector<int>{1, 2, 3, 4}), tested);
    EXPECT_EQ((vector<int>{2, 4}), transformed);
}

TEST(LazyQueryTest, DoesNotProbeAFilterOverAProjectionPastTheLimit) {
    vector<int> transformed;
    auto result = from(vector<int>{1, 2, 3})
        .select([&](int n) {
            transformed.push_back(n);
            return n * n;
        })
        .where([](int n) { return n >= 4; })
        .take(1)
        .to_vector();

    EXPECT_EQ((vector<int>{4}), result);
    EXPECT_FALSE(transformed.empty());
    EXPECT_EQ(transformed.end(), find(transformed.begin(), transformed.end(), 3));
}

TEST(LazyQueryTest, TakeZeroDoesNotStartTheSource) {
    istringstream input("1 2");
    int calls = 0;
    auto query = from(std::views::istream<int>(input))
        .select([&](int n) {
            ++calls;
            return n;
        })
        .where([](int n) { return n % 2 == 0; })
        .take(0);

    EXPECT_TRUE(query.to_vector().empty());
    EXPECT_EQ(0, calls);
    int unread = 0;
    input >> unread;
    EXPECT_EQ(1, unread);
}

TEST(LazyQueryTest, TakeDoesNotAdvanceASinglePassSourcePastTheLimit) {
    istringstream input("1 2 3");
    auto first = from(std::views::istream<int>(input)).take(1);
    EXPECT_EQ((vector<int>{1}), first.to_vector());
    int unread = 0;
    input >> unread;
    EXPECT_EQ(2, unread);
}

TEST_F(LinqxxTest, PointerOverloadsStillEvaluateEagerly) {
    vector<int> numbers{1, 2};
    int calls = 0;
    DataSet<vector<int>, vector<int>*> (*wrap)(vector<int>*) = &from;
    auto result = wrap(&numbers).where([&](int n) {
        ++calls;
        return n == 2;
    });
    EXPECT_EQ(2, calls);
    EXPECT_EQ((vector<int>{2}), *result.get());
    EXPECT_EQ(3, from(guests_).count());
}

}  // anonymous namespace
}  // namespace linqxx
