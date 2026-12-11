#ifndef BOOKSTORE_ACCOUNT_HPP
#define BOOKSTORE_ACCOUNT_HPP

#include "BlockList.hpp"
#include "MemoryRiver.hpp"
#include <optional>
#include <string>
#include <cctype>

class UserID : public std::string
{
public:
    UserID(const std::string& str):std::string(str)
    {
        int len = str.length();
        if(len == 0 || len > 30)
            throw std::string("Invalid\n");
        for(int i=0;i<len;++i)
            if(!isdigit(str[i]) && !isalpha(str[i]) && str[i] != '_')
                throw std::string("Invalid\n");
    }
    UserID(const char* s):UserID(std::string(s)){}
};
using Password = UserID;

class UserName: public std::string
{
public:
    UserName(const std::string& str):std::string(str)
    {
        int len = str.length();
        if(len == 0 || len > 30)
            throw std::string("Invalid\n");
        for(int i=0;i<len;++i)
            if(!std::isprint(static_cast<unsigned char>(str[i])))
                throw std::string("Invalid\n");
    }
    UserName(const char* s):UserName(std::string(s)){}
};

struct Account
{
    char userID[31];
    char password[31];
    char userName[31];
    int privilege;
};
// 只负责账户数据管理，不负责权限审查
class AccountManager
{
    
private:
    BlockList<31> B;
    /*
    M 中 info 布局
    1: flag. =0表示文件第一次创建，需要写入root账户
             =1表示不需要
    */
    MemoryRiver<Account> M;
public:
    AccountManager(const std::string& index = "accountIndex.bin",const std::string& record = "account.bin");
    //根据userID找出对应的account, 若存在, 写入acc并返回off，否则返回-1
    inline int getAccount(Account& acc, const UserID& userID)
    {
        std::optional<int> off = B.find(userID);
        if(!off)
            return -1;
        M.read(acc,*off);
        return *off;
    }
    /*
    包含register和useradd指令
    需要判断userID是否与已注册账户重复
    */
    void addAccount(const UserID& userID,const Password& password,const UserName& userName,int privilege);
    /*
    需要处理账户不存在和密码错误的情况
    */
    void changePassword(const UserID& userID,const std::optional<Password>& currentPassword,const Password& newPassword);
    /*
    需要处理账户不存在
    */
    void deleteAccount(const UserID& userID);
};

#endif