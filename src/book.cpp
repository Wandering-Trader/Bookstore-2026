#include "book.hpp"

BookFile::BookFile(const Book &book)
{
    memset(this,0,sizeof(BookFile));
    price100 = book.price100;
    memcpy(isbn,book.isbn.data(),book.isbn.size());
    memcpy(bookname,book.bookname.data(),book.bookname.size());
    memcpy(author,book.author.data(),book.author.size());
    memcpy(keyword,book.keyword.data(),book.keyword.size());
}

bool BookManager::getBookByOff(Book &book, const int &offset)
{
    BookFile bookFile;
    M.read(bookFile,offset);
    book = Book(bookFile);
    return true;
}

bool BookManager::getBookByISBN(Book &book, int &offset, const ISBN &isbn)
{
    std::optional<int> off = bISBN.find(isbn);
    if(!off)
        return false;
    return getBookByOff(book,offset = *off);
}

int BookManager::addBook(const Book &book)
{
    BookFile bookFile(book);
    int off = M.write(bookFile);
    BookRef ref(book.isbn,off);
    if(!book.bookname.empty())
        bBookName.insert(book.bookname,ref);
    if(!book.author.empty())
        bAuthor.insert(book.author,ref);
    bISBN.insert(book.isbn,off);
    int offStock = Stock.write(0);
    bStock.insert(book.isbn,offStock);
    std::vector<std::string> keys;
    getKeys(book.keyword, keys);
    for(auto& s: keys)
        bKeyword.insert(s,ref);
    return off;
}

void BookManager::modify(const int &off, const BookOptional &bookOpt)
{
    /*
    修改思路：
    无论如何MemoryRiver里的位置不会改变，因此off是常量
    考虑ISBN是否改变。若ISBN改变，所有BlockList都要修改。否则只有涉及到的参数对应的BlockList要修改。
    所谓的修改，在BlockList语境下，就是先删除再添加。
    这里插一个接下来要问AI的问题：BlockList里如何复用已经被删除的空间?还是说在当前数据规模下，是否复用影响不大
    */
    Book book;
    getBookByOff(book,off);
    std::vector<std::string> newKey;
    // 先检验newKey是否有重复
    if(bookOpt.keyword.has_value())
    {
        getKeys(*bookOpt.keyword,newKey);
        sort(newKey.begin(),newKey.end());
        int sz = newKey.size();
        for(int i = 1; i < sz; ++i)
        {
            if(newKey[i] == newKey[i-1])
                throw std::string("Invalid: duplicate elements in key\n");
        }
    }
    if(bookOpt.isbn.has_value())
    {
        // 检查 newISBN 和 ISBN一样，最高优先级
        const ISBN& newISBN = *bookOpt.isbn;
        if(newISBN == book.isbn)
            throw std::string("Invalid: modify ISBN to itself\n");
        auto exist = bISBN.find(newISBN);
        if (exist && *exist != off) 
            throw std::string("Invalid : two books share smae isbn");   // 已经有别的书占用
        std::optional<int> stock = bStock.find(book.isbn);
        bStock.erase(book.isbn,*stock);
        std::vector<std::string> keys;
        getKeys(book.keyword, keys);
        BookRef oldRef(book.isbn,off),newRef(newISBN,off);
        bISBN.erase(book.isbn,off);
        bBookName.erase(book.bookname,oldRef);
        bAuthor.erase(book.author,oldRef);
        for(auto& key:keys)
            bKeyword.erase(key,oldRef);
        // construct new book
        book.isbn = newISBN;
        if(bookOpt.bookname.has_value())
            book.bookname = *bookOpt.bookname;
        if(bookOpt.author.has_value())
            book.author = *bookOpt.author;
        if(bookOpt.keyword.has_value())
        {
            book.keyword = *bookOpt.keyword;
            keys = newKey;
        }
        if(bookOpt.price100.has_value())
            book.price100 = *bookOpt.price100;
        M.update(BookFile(book),off);
        bISBN.insert(newISBN,off);
        bStock.insert(newISBN,*stock);
        if(!book.bookname.empty())
            bBookName.insert(book.bookname,newRef);
        if(!book.author.empty())
            bAuthor.insert(book.author,newRef);
        for(auto& key:keys)
            bKeyword.insert(key,newRef);
    }
    else
    {
        BookRef ref(book.isbn,off);
        if(bookOpt.bookname.has_value() && *bookOpt.bookname != book.bookname)
        {
            bBookName.erase(book.bookname,ref);
            book.bookname = *bookOpt.bookname;
            bBookName.insert(book.bookname,ref);
        }
        if(bookOpt.author.has_value() && *bookOpt.author != book.author)
        {
            bAuthor.erase(book.author,ref);
            book.author = *bookOpt.author;
            bAuthor.insert(book.author,ref);
        }
        if(bookOpt.keyword.has_value())
        {
            std::vector<std::string> oldKeys,newKeys;
            getKeys(book.keyword,oldKeys);
            sort(oldKeys.begin(),oldKeys.end());
            book.keyword = *bookOpt.keyword;
            getKeys(book.keyword,newKeys);
            sort(newKeys.begin(),newKeys.end());
            if(oldKeys != newKeys)
            {
                for(auto& key : oldKeys)
                    bKeyword.erase(key,ref);
                for(auto& key : newKeys)
                    bKeyword.insert(key,ref);
            }
        }
        if(bookOpt.price100.has_value())
            book.price100 = *bookOpt.price100;
        M.update(BookFile(book),off);
    }
}

void BookManager::show(const BookOptional &bookOpt)
{
    Show tmp(*this);
    if(bookOpt.isbn.has_value())
    {
        auto offOptional = bISBN.find(*bookOpt.isbn);
        // 未找到 则不发任务，tmp.printed自动保留false
        if(offOptional)
        {
            int off = *offOptional;
            tmp(off);
        }
    }
    else if(bookOpt.bookname.has_value())
        bBookName.find_all(*bookOpt.bookname,tmp);
    else if(bookOpt.author.has_value())
        bAuthor.find_all(*bookOpt.author,tmp);
    else if(bookOpt.keyword.has_value())
    {
        std::vector<std::string> keys;
        getKeys(*bookOpt.keyword,keys);
        if(keys.size() != 1)
            throw std::string("Invalid : keyword contains multipule keys");
        bKeyword.find_all(*bookOpt.keyword,tmp);
    }
    // want all entries
    else
        bISBN.for_each(tmp);
    if(!tmp.printed)
        std::cout << "\n";
}

long long BookManager::buy(const std::string &isbn, int quantity)
{
    Book book;
    int off;
    if(!getBookByISBN(book,off,isbn))
        throw std::string("Invalid : no such book");
    int offStock = getOptionalValue(bStock.find(isbn));
    long long stock;
    Stock.read(stock,offStock);
    if(stock < quantity)
        throw std::string("Invalid : book stock not enough");
    stock -= quantity;
    Stock.update(stock,offStock);
    return quantity * book.price100;
}

void BookManager::import(const int &off, int quantity)
{
    Book book;
    getBookByOff(book,off);
    int offStock = getOptionalValue(bStock.find(book.isbn));
    long long stock;
    Stock.read(stock,offStock);
    stock += quantity;
    Stock.update(stock,offStock);
}

void getKeys(const Keyword& keyword, std::vector<std::string> &keys)
{
    if(keyword.empty())
        return;
    size_t start = 0;
    while(true)
    {
        size_t pos = keyword.find('|', start);
        size_t len = (pos == keyword.npos ? keyword.size() : pos) - start;
        if (len == 0) 
            throw std::string("Invalid empty key\n");
        keys.emplace_back(keyword, start, len);  
        if (pos == keyword.npos) 
            return;
        start = pos + 1;
    }
}

void printBook(const Book &book,long long stock)
{
    std::cout << book.isbn << "\t" << book.bookname << "\t" << book.author << "\t" << book.keyword << "\t" << std::fixed << std::setprecision(2) << book.price100 / 100.0 << "\t" << stock << "\n";
}

void printBook(const BookFile &bookFile, long long stock)
{
    std::cout << bookFile.isbn << "\t" << bookFile.bookname << "\t" << bookFile.author << "\t" << bookFile.keyword << "\t" << std::fixed << std::setprecision(2) << bookFile.price100 / 100.0 << "\t" << stock << "\n";
}

int getOptionalValue(const std::optional<int> &opt)
{
    if(!opt)
        throw "Invalid: optional no value\n";
    return *opt;
}
