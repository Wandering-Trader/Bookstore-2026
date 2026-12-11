#include "BookStore.hpp"
#include <string>
#include <vector>
#include <iostream>
#include <optional>
#include <charconv>
#include <climits>
#include <cmath>

void BookStore::run()
{
    std::string line;
    std::vector<std::string> tokens;
    while(getline(std::cin,line))
    {   
        try
        {
            for(auto& c:line)
            {
                if(!(c == ' ' || (c >= 0x21 && c <= 0x7E)))
                    throw std::string("Invalid : unidentified character\n");
            }
            tokens.clear();
            if(!Tokenize(line,tokens))
            {
                std::cout << "Invalid\n";
                continue;
            }
            // blank line
            if(tokens.empty())
                continue;
            execute(tokens);
        }
        catch(const std::string& s) { std::cout << "Invalid\n"; }
        catch(const char* s) { std::cout << s << "\n"; }
        catch(...) { std::cerr << "unexpected exception\n"; }
        if(!running)
            return;
    }
}

bool BookStore::Tokenize(const std::string& line, std::vector<std::string>& tokens)
{
    std::stringstream ss(line);
    std::string str;
    while(ss >> str)
        tokens.push_back(str);
    return true;
}

void BookStore::execute(const std::vector<std::string> &tokens)
{
    // su [UserID] ([Password])?
    if(tokens[0] == "su")
    {
        if(tokens.size() == 2)
            session.login(tokens[1],std::nullopt);
        else if(tokens.size() == 3)
            session.login(tokens[1],Password(tokens[2]));
        else
            throw std::string("Invalid length\n");
    }
    // logout
    else if(tokens[0] == "logout")
    {
        if(tokens.size() == 1)
            session.logout();
        else
            throw std::string("Invalid length\n");
    }
    // register [UserID] [Password] [Username]
    else if(tokens[0] == "register")
    {
        if(tokens.size() == 4)
            session.Register(tokens[1],tokens[2],tokens[3]);
        else
            throw std::string("Invalid length\n");
    }
    // passwd [UserID] ([CurrentPassword])? [NewPassword]
    else if(tokens[0] == "passwd")
    {
        if(tokens.size() == 3)
            session.passwd(tokens[1],std::nullopt,Password(tokens[2]));
        else if(tokens.size() == 4)
            session.passwd(tokens[1],Password(tokens[2]),Password(tokens[3]));
        else
            throw std::string("Invalid length\n");
    }
    // useradd [UserID] [Password] [Privilege] [Username]
    else if(tokens[0] == "useradd")
    {
        if(tokens.size() == 5)
        {
            // privilege is not a one-digit-number
            if(tokens[3].length() != 1 || !isdigit(tokens[3][0]))
                throw std::string("Invalid privilege\n");
            int privilege = tokens[3][0] - '0';
            session.useradd(tokens[1],tokens[2],privilege,tokens[4]);
        }
        else
            throw std::string("Invalid length\n");
    }
    // delete [UserID]
    else if(tokens[0] == "delete")
    {
        if(tokens.size() == 2)
            session.Delete(tokens[1]);
        else
            throw std::string("Invalid length\n");
    }
    else if(tokens[0] == "exit" || tokens[0] == "quit")
    {
        if(tokens.size() > 1)
            throw std::string("Invalid : too many arguments for exit\n");
        running = false;
    }
    else if(tokens[0] == "show" && tokens.size() >= 2 && tokens[1] == "finance")
    {
        if(tokens.size() > 3)
            throw std::string("Invalid : too many arguments for show finance\n");
        std::optional<int> count;
        if(tokens.size() == 2)
            session.showFinance(count);
        else
        {
            Count cnt_str = tokens[2];
            long long cnt;
            auto [ptr, ec] = std::from_chars(cnt_str.data(), cnt_str.data() + cnt_str.size(), cnt);
            if(ec != std::errc{} || ptr != cnt_str.data() + cnt_str.size() || cnt > INT_MAX)
                throw std::string("Invalid : wrong count\n");
            count = static_cast<int>(cnt);
            session.showFinance(count);
        }
    }
    else if(tokens[0] == "show")
    {
        if(tokens.size() > 2)
            throw std::string("Invalid : too many arguments for show");
        BookOptional bookOpt;
        if(tokens.size() == 1)
            session.show(bookOpt);
        else
        {
            addOptional(bookOpt,tokens[1]);
            if(bookOpt.price100)
                throw std::string("Invalid : argument price for show\n");
            session.show(bookOpt);
        }
    }
    else if(tokens[0] == "buy")
    {
        if(tokens.size() != 3)
            throw std::string("Invalid : wrong length\n");
        const std::string& isbn = tokens[1];
        const Quantity& Q = tokens[2]; // Quantity
        long long q;
        auto [ptr, ec] = std::from_chars(Q.data(), Q.data() + Q.size(), q);
        // succeed
        if(ec == std::errc{} && ptr == Q.data() + Q.size() && q <= INT_MAX && q > 0)
            session.buy(isbn,q);
        else
            throw std::string("Invalid : wrong quantity\n");
    }
    else if(tokens[0] == "select")
    {
        if(tokens.size() != 2)
            throw std::string("Invalid : wrong length\n");
        session.select(tokens[1]);
    }
    else if(tokens[0] == "modify")
    {
        if(tokens.size() == 1)
            throw std::string("Invalid : wrong length\n");
        BookOptional bookOpt;
        int sz = tokens.size();
        for(int i = 1; i < sz; ++i)
            addOptional(bookOpt,tokens[i]);
        session.modify(bookOpt);
    }
    else if(tokens[0] == "import")
    {
        if(tokens.size() != 3)
            throw std::string("Invalid : wrong length\n");
        const Quantity& Q = tokens[1];
        const TotalCost& totalCost = tokens[2];
        long long q;
        auto [ptr, ec] = std::from_chars(Q.data(), Q.data() + Q.size(), q);
        if(ec != std::errc{} || ptr != Q.data() + Q.size() || q <= 0 || q > INT_MAX)
            throw std::string("Invalid : wrong quantity\n");
        double tCost;
        auto [ptr1,ec1] = std::from_chars(totalCost.data(), totalCost.data() + totalCost.size(), tCost);
        if(ec1 != std::errc{} || ptr1 != totalCost.data() + totalCost.size() || tCost <= 0)
            throw std::string("Invalid : wrong quantity\n");
        long long tCost100 = std::llround(tCost * 100);
        session.import(q,tCost100);
    }
    else
        throw std::string("Invalid\n");
}

void addOptional(BookOptional &bookOpt, const std::string &str)
{
    size_t pos = str.find('=');
    // 不存在=,开头不是-，以及-和=之间无字符
    if(pos == str.npos || str[0] != '-' || pos < 2)
        throw std::string("Invalid : Argument Syntax wrong\n");
    std::string varType = str.substr(1, pos - 1);
    std::string varValue = str.substr(pos + 1, str.length() - pos - 1);
    if(varType == "name" || varType == "author" || varType == "keyword")
    {
        if(varValue.length() < 3 || varValue[0] != '"' || varValue.back() != '"')
            throw std::string("Invalid : Argument Syntax wrong\n");
        varValue = varValue.substr(1,varValue.length() - 2);
    }
    if(varValue.empty())
        throw std::string("Invalid : empty argument\n");
    if(varType == "ISBN")
    {
        if(bookOpt.isbn)
            throw std::string("Invalid : duplicate argument\n");
        bookOpt.isbn = varValue;
    }
    else if(varType == "name")
    {
        if(bookOpt.bookname)
            throw std::string("Invalid : duplicate argument\n");
        bookOpt.bookname = varValue;
    }
    else if(varType == "author")
    {
        if(bookOpt.author)
            throw std::string("Invalid : duplicate argument\n");
        bookOpt.author = varValue;
    }
    else if(varType == "keyword")
    {
        if(bookOpt.keyword)
            throw std::string("Invalid : duplicate argument\n");
        bookOpt.keyword = varValue;
    }
    else if(varType == "price")
    {
        if(bookOpt.price100)
            throw std::string("Invalid : duplicate argument\n");
        double price;
        auto [ptr, ec] = std::from_chars(varValue.data(),varValue.data() + varValue.length(), price);
        if(ec != std::errc{} || ptr != varValue.data() + varValue.length() || price < 0)
            throw std::string("Invalid : wrong price\n");
        bookOpt.price100 = std::llround(100 * price);
    }
    else
        throw std::string("Invalid : unidentified varType\n");
}
