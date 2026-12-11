#include "log.hpp"

void LogManager::addFinance(long long amount100)
{
    mFinance.write(amount100);
}

void LogManager::showFinance(std::optional<int> count)
{
    long long income100 = 0, outgoing100 = 0;
    int cnt = mFinance.count();
    int L, R = cnt - 1;
    if(!count)
        L = 0;
    else
    {
        if(*count == 0)
        {
            std::cout << "\n";
            return;
        }
        L = cnt - *count;
        if(L < 0)
            throw std::string("Invalid : too many logs\n");
    }
    for(int i=L;i<=R;++i)
    {
        long long x;
        mFinance.read(x,mFinance.offset_of(i));
        if(x > 0) income100 += x;
        else outgoing100 -= x;
    }
    std::cout << "+ " << std::fixed << std::setprecision(2) << income100 / 100.0 << " - " << outgoing100 / 100.0 << "\n";
}
