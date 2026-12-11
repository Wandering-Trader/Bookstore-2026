#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <optional>
#include <algorithm>
#include <iomanip>
#include "BlockList.hpp"
#include "MemoryRiver.hpp"

class ISBN : public std::string
{
public:
    ISBN(const std::string& s) : std::string(s)
    {
        int len = s.length();
        if(len < 1 || len > 20)
            throw std::string("Invalid length isbn\n");
        for(int i = 0; i < len; ++i)
            if(!isprint(static_cast<unsigned char>(s[i])))
                throw std::string("Invalid character in isbn\n");
    }
    ISBN(const char* s) : ISBN(std::string(s)){}
};

class BookName : public std::string
{
public:
    BookName(const std::string& s) : std::string(s)
    {
        int len = s.length();
        if(len > 60)
            throw std::string("Invalid length in bookname, author or keyword\n");
        for(int i = 0; i < len; ++i)
            if(!isprint(static_cast<unsigned char>(s[i])) || s[i] == '"')
                throw std::string("Invalid character in bookname, author or keyword\n");
    }
    BookName(const char* s) : BookName(std::string(s)){}
};

using Author = BookName;
using Keyword = BookName;

class Quantity : public std::string
{
public:
    Quantity(const std::string& s) : std::string(s)
    {
        int len = s.length();
        if(len > 10 || len == 0)
            throw std::string("Invalid length in quantity\n");
        for(int i = 0; i < len; ++i)
            if(!isdigit(static_cast<unsigned char>(s[i])))
                throw std::string("Invalid character in quantity\n");
    }
    Quantity(const char* s) : Quantity(std::string(s)){}
};

class Price : public std::string
{
public:
    Price(const std::string& s) : std::string(s)
    {
        int len = s.length();
        if(len > 13 || len == 0)
            throw std::string("Invalid length in price\n");
        for(int i = 0; i < len; ++i)
            if(!isdigit(static_cast<unsigned char>(s[i])) && s[i] != '.')
                throw std::string("Invalid character in price\n");
    }
    Price(const char* s) : Price(std::string(s)){}
};

using TotalCost = Price;

struct Book;

struct BookFile
{
    char isbn[21] = {};
    char bookname[61] = {};
    char author[61] = {};
    char keyword[61] = {};
    long long price100 = 0; // 100倍原始数据
    BookFile() = default;
    explicit BookFile(const Book& book);
};

struct Book
{
    ISBN isbn = "NONE";
    BookName bookname = "";
    Author author = "";
    Keyword keyword = "";
    long long price100 = 0;
    Book() = default;
    explicit Book(const BookFile& bookFile) : isbn(bookFile.isbn),bookname(bookFile.bookname),author(bookFile.author),keyword(bookFile.keyword), price100(bookFile.price100) {}
};

struct BookOptional
{
    std::optional <ISBN> isbn;
    std::optional <BookName> bookname;
    std::optional <Author> author;
    std::optional <Keyword> keyword;
    std::optional <long long> price100;
};

struct BookRef
{
    char isbn[21] = {};
    int offset = 0;
    BookRef() = default;
    BookRef(const ISBN& s,int offset) : offset(offset)
    {
        memcpy(isbn,s.data(),s.size() + 1);
    }
    bool operator<(const BookRef& rhs) const
    {
        int cmp = memcmp(isbn,rhs.isbn,21);
        if(cmp != 0)
            return cmp < 0;
        return offset < rhs.offset;
    }
};

void printBook(const BookFile& bookFile, int stock);
int getOptionalValue(const std::optional<int>& opt);

class BookManager
{
private:
    MemoryRiver<BookFile> M;
    MemoryRiver<int> Stock;
    // map : isbn to offset(int)
    BlockList<21> bISBN;
    // map : bookname to (isbn,off)
    BlockList<61,BookRef> bBookName;
    // map : author to (isbn,off)
    BlockList<61,BookRef> bAuthor;
    // map : keyword to (isbn,off)
    BlockList<61,BookRef,256,8192> bKeyword;
    // map: isbn to stock.
    BlockList<21> bStock;
    class Show
    {
    private:
        BookManager& A;
    public:
        bool printed;
        Show(BookManager& A):A(A),printed(false){}
        void operator()(const BookRef& ref){ this->operator()(ref.offset); }
        // 效果为按show命令格式要求，打印在M中偏移为off的图书信息.
        void operator()(int off)
        {
            printed = true;
            BookFile bookFile;
            A.M.read(bookFile,off);
            int offset = getOptionalValue(A.bStock.find(bookFile.isbn));
            int stock;
            A.Stock.read(stock,offset);
            printBook(bookFile,stock);
        }
    };
public:
    BookManager() : M("book.bin"),bISBN("idx_isbn.bin"),bBookName("idx_bookname.bin"),bAuthor("idx_author.bin"),bKeyword("idx_keyword.bin"),bStock("idx_stock.bin"),Stock("stock.bin") {}
    bool getBookByOff(Book& book,const int& offset);
    bool getBookByISBN(Book& book, int& offset, const ISBN& isbn);
    // 只有select时选到不存在的ISBN才会创建图书，因此，此时书一定不存在.
    // 返回新建图书的offset
    int addBook(const Book& book);
    // Book 传非常量引用，在本函数内修改后交给上级复用
    // 需要辨别将ISBN修改为原有的ISBN的问题。
    void modify(const int& off, const BookOptional& bookOpt);
    // 传入前确保参数至多一个，且参数存在时不为空
    // keyword 传入多个关键词， 无满足要求的书均由本函数处理
    void show(const BookOptional& bookOpt);
    // 传入前确认quantity是正整数. 返回值为购买金额的100倍. 不存在该图书的情况由本函数处理.
    long long buy(const std::string& isbn, int quantity);
    // 确保quantity是正整数
    void import(const int& off, int quantity);
};

void getKeys(const Keyword& keyword,std::vector<std::string>& keys);
void printBook(const Book& book, int stock);
// 我们相信它有值，如果没有值，抛出异常