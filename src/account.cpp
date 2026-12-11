#include "account.hpp"
#include <iostream>
#include <cstring>

AccountManager::AccountManager(const std::string& index,const std::string& record):B(index),M(record)
{
    int flag = 0;
    M.get_info(flag,1);
    if(!flag)
    {
        Account root = {"root","sjtu","root",7};
        int off = M.write(root);
        B.insert("root",off);
        M.write_info(1,1);
    }
}
void AccountManager::addAccount(const UserID& userID,const Password& password,const UserName& userName,int privilege)
{
    Account ans{};
    if(getAccount(ans,userID) != -1)
        throw std::string("Invalid\n");
    memcpy(ans.userID,userID.data(),userID.size() + 1);
    memcpy(ans.password,password.data(),password.size() + 1);
    memcpy(ans.userName,userName.data(),userName.size() + 1);
    ans.privilege = privilege;
    int off = M.write(ans);
    B.insert(userID,off);
}

void AccountManager::changePassword(const UserID& userID, const std::optional<Password>& currentPassword, const Password& newPassword)
{
    Account tgt{};
    int off = getAccount(tgt,userID);
    // user does not exist.
    if(off == -1)
        throw std::string("Invalid\n");
    // 只有调用方给了旧密码才校验；是否允许省略由命令层判断
    if(currentPassword && *currentPassword != tgt.password)
        throw std::string("Invalid\n");
    // 先清空再覆写
    memset(tgt.password,0,sizeof(tgt.password));
    memcpy(tgt.password,newPassword.data(),newPassword.size() + 1);
    M.update(tgt,off);
}

void AccountManager::deleteAccount(const UserID& userID)
{
    Account tgt{};
    int off = getAccount(tgt,userID);
    // account does not exist
    if(off == -1)
        throw std::string("Invalid\n");
    memset(&tgt,0,sizeof(tgt));
    M.update(tgt,off);
    B.erase(userID,off);
}
