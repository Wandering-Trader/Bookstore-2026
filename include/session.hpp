#pragma once

#include "account.hpp"
#include "book.hpp"
#include "log.hpp"
#include <iostream>
#include <optional>
#include <vector>

/*
维护登录栈和账号切换
*/
class Session
{
private:
    AccountManager accountManager;
    BookManager bookManager;
    LogManager logManager;
    struct AccountStack
    {
        UserID userID = "UNDEFINED";
        int privilege = 0;
        std::optional<int> off;
    };
    std::vector<AccountStack> loginStack;
public:
    Session();
    inline bool hasLoggedIn() const { return !loginStack.empty(); }
    // 调用前确保loginStack非空
    inline AccountStack& current() { return loginStack.back(); }
    // password 为空表示用户省略了密码，是否允许由权限规则判断
    void login(const UserID& userID,const std::optional<Password>& password);
    void logout();
    void Register(const UserID& userID,const Password& password,const UserName& userName);
    // currentPassword 为空表示用户省略了旧密码，仅 {7} 允许省略
    void passwd(const UserID& userID,const std::optional<Password>& currentPassword, const Password& newPassword);
    void useradd(const UserID& userID,const Password& password,int privilege, const UserName& userName);
    void Delete(const UserID& userID);
    void show(const BookOptional& bookOpt);
    void buy(const ISBN& isbn, int quantity);
    void select(const ISBN& isbn);
    void modify(const BookOptional& bookOpt);
    void import(int quantity,long long totalCost100);
    void showFinance(std::optional<int> count);
};