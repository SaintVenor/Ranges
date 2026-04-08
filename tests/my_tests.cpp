#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <vector>
#include <string>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <optional>
#include <expected>
#include <algorithm>

#include "AsDataFlow.h"
#include "AsVector.h"
#include "Transform.h"
#include "Filter.h"
#include "Range.h"
#include "DropNullopt.h"
#include "Split.h"
#include "OpenFiles.h"
#include "Dir.h"
#include "Out.h"
#include "Write.h"
#include "Join.h"
#include "SplitExpected.h"
#include "AggregateByKey.h"
#include "processing.h"

using namespace testing;
namespace fs = std::filesystem;

class FullLibraryTest : public Test {
protected:
    fs::path root;

    void SetUp() override {
        const testing::TestInfo* const test_info =
            testing::UnitTest::GetInstance()->current_test_info();
        
        std::string unique_dir = std::string("test_run_") + 
                                 test_info->test_suite_name() + "_" + 
                                 test_info->name();
        
        std::replace(unique_dir.begin(), unique_dir.end(), '/', '_');

        root = fs::current_path() / unique_dir;

        if (fs::exists(root)) fs::remove_all(root);
        fs::create_directories(root);
    }

    void TearDown() override {
        if (fs::exists(root)) fs::remove_all(root);
    }

    void CreateFile(const std::string& name, const std::string& content) {
        fs::path p = root / name;
        fs::create_directories(p.parent_path());
        
        std::ofstream f(p);
        f << content;
        f.flush();
    }
};


TEST_F(FullLibraryTest, DirFlat) {
    CreateFile("1.txt", "");
    CreateFile("2.txt", "");

    auto result = Dir(root.string(), false) | AsVector();

    EXPECT_EQ(result.size(), 2);
}

TEST_F(FullLibraryTest, DirRecursive) {
    CreateFile("sub/2.txt", "");
    CreateFile("1.txt", "");

    auto result = Dir(root.string(), true) | AsVector();

    EXPECT_EQ(result.size(), 2);
}

TEST_F(FullLibraryTest, SplitSingle) {
    CreateFile("test_single.txt", "hello");

    auto result = Dir(root.string(), false) | OpenFiles() | Split(",") | AsVector();

    EXPECT_THAT(result, ElementsAre("hello"));
}

TEST_F(FullLibraryTest, SplitMultiFile) {
    CreateFile("a.txt", "a,b");
    CreateFile("b.txt", "c,d");

    auto result = Dir(root.string(), false) | OpenFiles() | Split(",") | AsVector();

    EXPECT_THAT(result, UnorderedElementsAre("a", "b", "c", "d"));
}

TEST_F(FullLibraryTest, MegaPipelineFiles) {
    CreateFile("f1.txt", "1,2,3");
    CreateFile("f2.txt", "2,3,4");

    auto result = Dir(root.string(), false)
        | OpenFiles()
        | Split(",")
        | Transform([](std::string s){ return std::stoi(s); })
        | Filter([](int x){ return x > 1; })
        | Transform([](int x){ return x * 10; })
        | AggregateByKey(0uz, [](int, size_t& c){++c;}, [](int x){return x;})
        | AsVector();

    EXPECT_THAT(result, UnorderedElementsAre(
        std::make_pair(20, 2uz), std::make_pair(30, 2uz), std::make_pair(40, 1uz)
    ));
}


TEST(BasicTest, EmptyInput) {
    std::vector<int> empty;

    auto result = AsDataFlow(empty) | Transform([](int x){return x;}) | AsVector();

    EXPECT_TRUE(result.empty());
}


TEST(BasicTest, FilterAll) {
    std::vector<int> data = {1, 2, 3};

    auto result = AsDataFlow(data) | Filter([](int){return false;}) | AsVector();

    EXPECT_EQ(result.size(), 0);
}

TEST(BasicTest, TypeConversion) {
    std::vector<int> data = {42};

    auto result = AsDataFlow(data) | Transform([](int x){return std::to_string(x);}) | AsVector();

    EXPECT_THAT(result, ElementsAre("42"));
}


TEST(NulloptTest, AllNull) {
    std::vector<std::optional<int>> data = {std::nullopt, std::nullopt};

    auto result = AsDataFlow(data) | DropNullopt() | AsVector();

    EXPECT_TRUE(result.empty());
}


TEST(NulloptTest, MixedNull) {
    std::vector<std::optional<int>> data = {1, std::nullopt, 2};

    auto result = AsDataFlow(data) | DropNullopt() | AsVector();

    EXPECT_THAT(result, ElementsAre(1, 2));
}


TEST(OutputTest, OutStream) {
    std::vector<std::string> data = {"hi", "!"};
    std::stringstream ss;

    AsDataFlow(data) | Out(ss);

    EXPECT_EQ(ss.str(), "hi!");
}


TEST(OutputTest, WriteStream) {
    std::vector<int> data = {1, 2};
    std::stringstream ss;

    AsDataFlow(data) | Write(ss, "->");

    EXPECT_EQ(ss.str(), "1->2->");
}


TEST(JoinTest, JoinSimple) {
    std::vector<KV<int, int>> left = {{1, 10}};
    std::vector<KV<int, int>> right = {{1, 100}};

    auto result = AsDataFlow(left) | Join(AsDataFlow(right)) | AsVector();

    ASSERT_EQ(result.size(), 1);
    EXPECT_EQ(result[0].joined.value(), 100);
}


TEST(JoinTest, JoinNoMatch) {
    std::vector<KV<int, int>> left = {{1, 10}};
    std::vector<KV<int, int>> right = {{2, 200}};

    auto result = AsDataFlow(left) | Join(AsDataFlow(right)) | AsVector();

    ASSERT_EQ(result.size(), 1);
    EXPECT_FALSE(result[0].joined.has_value());
}


TEST(ExpectedTest, OnlyGood) {
    std::vector<std::expected<int, int>> data = {1, 2};

    auto flows = AsDataFlow(data) | SplitExpected();
    auto good = flows.second | AsVector();
    auto bad = flows.first | AsVector();

    EXPECT_THAT(good, ElementsAre(1, 2));
    EXPECT_TRUE(bad.empty());
}


TEST(ExpectedTest, OnlyBad) {
    std::vector<std::expected<int, int>> data = {std::unexpected(404)};
    
    auto flows = AsDataFlow(data) | SplitExpected();
    auto bad = flows.first | AsVector();

    EXPECT_THAT(bad, ElementsAre(404));
}


TEST(AggTest, Count) {
    std::vector<std::string> data = {"x", "x", "y"};

    auto result = AsDataFlow(data) 
        | AggregateByKey(0uz, [](const auto&, size_t& c){++c;}, [](auto& s){return s;})
        | AsVector();

    EXPECT_THAT(result, UnorderedElementsAre(std::make_pair("x", 2uz), std::make_pair("y", 1uz)));
}


TEST(AggTest, StringAcc) {
    std::vector<std::pair<int, std::string>> data = {{1, "a"}, {1, "b"}};

    auto result = AsDataFlow(data)
        | AggregateByKey(std::string(""), [](auto& p, auto& acc){acc += p.second;}, [](auto& p){return p.first;})
        | AsVector();

    EXPECT_THAT(result, ElementsAre(std::make_pair(1, "ab")));
}


TEST(MegaPipeline, ExpectedAndOptional) {
    using Exp = std::expected<std::optional<int>, std::string>;
    std::vector<Exp> data = {
        std::optional<int>(10), 
        std::nullopt, 
        std::unexpected("err"), 
        std::optional<int>(20)
    };

    auto flows = AsDataFlow(data) | SplitExpected();
    auto result = flows.second | DropNullopt() | Transform([](int x){ return x * 2; }) | AsVector();

    EXPECT_THAT(result, ElementsAre(20, 40));
}