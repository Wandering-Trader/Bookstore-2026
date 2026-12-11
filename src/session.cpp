#include "session.hpp"

Session::Session() : accountManager(), loginStack(), bookManager(), logManager() {}

void Session::login(const UserID& userID, const std::optional<Password>& password)
{
    Account acc{};
    int off = accountManager.getAccount(acc,userID);
    // account does not exists
    if(off == -1)
        throw std::string("Invalid account does not exists\n");
    std::string pwd(acc.password);
    // password omitted when it shouldn't be
    if(!password && (!hasLoggedIn() || current().privilege <= acc.privilege))
        throw std::string("Invalid password omitted\n");
    // password wrong
    if(password && *password != pwd)
        throw std::string("Invalid password wrong\n");
    AccountStack accS = {userID,acc.privilege};
    loginStack.push_back(accS);
}

void Session::logout()
{
    if(!hasLoggedIn())
        throw std::string("Invalid\n");
    loginStack.pop_back();
}

void Session::Register(const UserID& userID, const Password& password, const UserName& userName)
{
   accountManager.addAccount(userID,password,userName,1);
}

void Session::passwd(const UserID &userID, const std::optional<Password> &currentPassword, const Password &newPassword)
{
    if(!hasLoggedIn() || current().privilege < 1)
        throw std::string("Invalid\n");
    // 省略旧密码只有 {7} 允许
    if(!currentPassword && current().privilege != 7)
        throw std::string("Invalid\n");
    accountManager.changePassword(userID,currentPassword,newPassword);
}

void Session::useradd(const UserID &userID, const Password &password, int privilege, const UserName &userName)
{
    if(!hasLoggedIn() || current().privilege < 3)
        throw std::string("Invalid\n");
    // current privilege should be strictly greater than the new privilege
    if(current().privilege <= privilege)
        throw std::string("Invalid\n");
    // check invalid privilege
    if(privilege != 1 && privilege != 3 && privilege != 7)
        throw std::string("Invalid\n");
    accountManager.addAccount(userID,password,userName,privilege);
}

void Session::Delete(const UserID &userID)
{
    if(!hasLoggedIn() || current().privilege < 7)
        throw std::string("Invalid\n");
    // check whether the account has been logged in
    for(const auto& acc:loginStack)
    {
        if(acc.userID == userID)
            throw std::string("Invalid\n");
    }
    accountManager.deleteAccount(userID);
}

void Session::show(const BookOptional &bookOpt)
{
    if(!hasLoggedIn())
        throw std::string("Invalid : No authority for show\n");
    bookManager.show(bookOpt);
}

void Session::buy(const ISBN &isbn, int quantity)
{
    if(!hasLoggedIn())
        throw std::string("Invalid : No authority for buy\n");
    long long income100 = bookManager.buy(isbn,quantity);
    std::cout << std::fixed << std::setprecision(2) << income100 / 100.0 << "\n";
    logManager.addFinance(income100);
}

void Session::select(const ISBN &isbn)
{
    if(!hasLoggedIn() || current().privilege < 3)
        throw std::string("Invalid : No authority for select\n");
    Book book;
    int off;
    if(bookManager.getBookByISBN(book,off,isbn))
        current().off = off;
    // create new book with given isbn
    else
    {
        book.isbn = isbn;
        current().off = bookManager.addBook(book);
    }
}

void Session::modify(const BookOptional &bookOpt)
{
    if(!hasLoggedIn() || current().privilege < 3)
        throw std::string("Invalid : No authority for modify\n");
    if(!current().off)
        throw std::string("Invalid : No book selected\n");
    bookManager.modify(*current().off, bookOpt);
}

void Session::import(int quantity, long long totalCost100)
{
    if(!hasLoggedIn() || current().privilege < 3)
        throw std::string("Invalid : No authority for import\n");
    if(!current().off)
        throw std::string("Invalid : No book selected\n");
    bookManager.import(*current().off,quantity);
    logManager.addFinance(-totalCost100);
}

void Session::showFinance(std::optional<int> count)
{
    if(!hasLoggedIn() || current().privilege < 7)
        throw std::string("Invalid : No authority for show finance\n");
    logManager.showFinance(count);
}
