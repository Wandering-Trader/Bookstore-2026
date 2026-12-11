#pragma once

#include "MemoryRiver.hpp"
#include "BlockList.hpp"
#include <iostream>
#include <optional>
#include <iomanip>

struct Log
{

};

class LogManager
{
private:
    MemoryRiver <long long> mFinance;
    MemoryRiver <Log> mLog;
    // map : operator to offset in mLog
    BlockList <31> bEmployee;
public:
    LogManager() : mFinance("finance.bin"), mLog("log.bin"), bEmployee("idx_employee.bin") {}
    void addFinance(long long amount100);
    void showFinance(std::optional<int> count);
};