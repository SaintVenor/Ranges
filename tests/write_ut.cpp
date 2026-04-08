#include <gtest/gtest.h>

#include <sstream>
#include <vector>

#include "AsDataFlow.h"
#include "Write.h"
#include "Range.h"

TEST(WriteTest, Write) {
    std::vector<int> input = {1, 2, 3, 4, 5};
    std::stringstream file_emulator;
    AsDataFlow(input) | Write(file_emulator, '|');
    ASSERT_EQ(file_emulator.str(), "1|2|3|4|5|");
}
