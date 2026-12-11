#pragma once

#include "session.hpp"
#include <string>
#include <vector>
#include <iostream>

using Count = Quantity;

class BookStore
{
public:
    BookStore():session(){}
    void run();
private:
    Session session;
    bool running = true;
    bool Tokenize(const std::string& line,std::vector<std::string>& tokens);
    void execute(const std::vector<std::string>& tokens);
};
// 需要确保BookOptional类中每一项只有一个值，如有冲突直接throw
void addOptional(BookOptional& bookOpt,const std::string& str);