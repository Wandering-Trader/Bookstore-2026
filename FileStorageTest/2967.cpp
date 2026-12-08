#include<iostream>
#include<fstream>
#include<filesystem>
#include<cstring>
#define CAP 256
#define CAP_HALF 128
template<int info_len = 4>
class Storage
{
private:
    std::fstream file;
    std::string file_name;
/*
file structure
1. 4 int dirHead,dataHead,dirNum,blockNum, 16Bytes
2. dir section: 1024 terms with maxKey's index and value, and blockOffSet
Note that dir are increasing.
3. dataBlock section: count(of entries),next(index) and entries(increasing).

*/
    struct Entry
    {
        char key[65];
        int value;
    };
    /*
        key[65]
        value
        blockOffset
    */
    struct DirEntry{char key[65];int value; int blockOffset;};
    // next: the offset of next block.
    struct Block{int count,next; Entry e[CAP];};
public:
    Storage(const std::string& FN):file_name(FN)
    {
        file_name = FN;
        if(std::filesystem::exists(FN))
            file.open(file_name, std::ios::in | std::ios::out | std::ios::binary);
        else
        {
            file.open(file_name,std::ios::out | std::ios::binary);
            int tmp = 0;
            for (int i = 0; i < info_len; ++i)
                file.write(reinterpret_cast<char *>(&tmp), sizeof(int));
            write_info(16,1);
            write_info(16 + 1024 * sizeof(DirEntry),2);
            file.close();
            file.open(file_name,std::ios::in | std::ios::out | std::ios::binary);
        }
    }
    ~Storage()
    {
        file.close();
    }
    void get_info(int &tmp, int n) 
    {
        if (n > info_len || n < 1) return;
        file.seekg(sizeof(int) * (n-1));
        file.read(reinterpret_cast<char*>(&tmp), sizeof(int));
    }
    void write_info(int tmp, int n) 
    {
        if (n > info_len || n < 1) return;
        file.seekp(sizeof(int) * (n-1));
        file.write(reinterpret_cast<char*>(&tmp),sizeof(int));
    }
    // return the offset of the block
    void readDir(DirEntry& d,int id)
    {
        int dirHead;
        get_info(dirHead,1);
        file.seekg(dirHead + id * sizeof(DirEntry));
        file.read(reinterpret_cast<char*>(&d),sizeof(DirEntry));
    }
    void writeDir(const DirEntry& d,int id)
    {
        int dirHead;
        get_info(dirHead,1);
        file.seekp(dirHead + id * sizeof(DirEntry));
        file.write(reinterpret_cast<const char*>(&d),sizeof(DirEntry));
    }
    void readBlock(Block& b,int off)
    {
        file.seekg(off);
        file.read(reinterpret_cast<char*>(&b),sizeof(int) * 2);
        file.read(reinterpret_cast<char*>(b.e),sizeof(Entry) * b.count);
    }
    void writeBlock(const Block& b, int off)
    {
        file.seekp(off);
        file.write(reinterpret_cast<const char*>(&b),sizeof(int) * 2);
        file.write(reinterpret_cast<const char*>(b.e),sizeof(Entry) * b.count);
    }
    void allocateBlock(int off)
    {
        file.seekp(off + sizeof(Block) - 1);
        char zero = 0;
        file.write(&zero,1);
    }
    int locateBlock(const std::string& index,int value)
    {
        char qk[65] = {};
        std::memcpy(qk,index.data(),std::min<size_t>(index.size(),64));
        int l = 0;
        int r;
        int dirHead,dirNum;
        get_info(dirNum,3);
        get_info(dirHead,1);
        r = dirNum;
        while(l<r)
        {
            int mid = (l+r) / 2;
            DirEntry d;
            readDir(d,mid);
            int cmp = std::memcmp(d.key,qk,65);
            if(cmp < 0 || (cmp == 0 && d.value < value))
                l = mid + 1;
            else
                r = mid;
        }
        return l;
    }
    void insert(const std::string& index,int value)
    {
        int dirNum,dataHead,dirHead;
        get_info(dirHead,1);
        get_info(dataHead,2);
        get_info(dirNum,3);
        char qk[65] = {};
        memcpy(qk,index.data(),std::min<size_t>(64,index.size()));
        // the first element: create a new dir and a new block
        if(dirNum == 0)
        {
            // write Dir
            DirEntry d{};
            memcpy(d.key,qk,64);
            d.value = value;
            d.blockOffset = dataHead;
            file.seekp(dirHead);
            file.write(reinterpret_cast<char*>(&d),sizeof(DirEntry));
            // write DataBlock
            Block b{};
            memcpy(b.e[0].key,qk,64);
            b.e[0].value = value;
            b.count = 1;
            b.next = 0;
            allocateBlock(dataHead);
            writeBlock(b,dataHead);
            write_info(1,3);
            return;
        }
        int idBlock = locateBlock(index,value);
        if(idBlock == dirNum) idBlock = dirNum - 1;
        DirEntry d; 
        readDir(d,idBlock);
        int off = d.blockOffset;
        Block b;
        readBlock(b,off);
        if(b.count == CAP)
        {
            DirEntry buf[dirNum + 1];
            file.clear();
            file.seekg(dirHead);
            file.read(reinterpret_cast<char*>(buf),dirNum * sizeof(DirEntry));
            // split Block
            Block newb;
            DirEntry newDir;
            b.count = newb.count = CAP_HALF;
            newb.next = b.next;
            memcpy(newb.e,b.e + CAP_HALF,sizeof(Entry) * CAP_HALF);
            memset(b.e + CAP_HALF,0,sizeof(Entry) * CAP_HALF);
            file.seekg(0,std::ios::end);
            int newOffset = static_cast<int>(file.tellp());
            allocateBlock(newOffset);
            b.next = newOffset;
            writeBlock(b,off);
            writeBlock(newb,b.next);
            // update dir section
            memmove(buf + idBlock + 1,buf + idBlock,(dirNum - idBlock) * sizeof(DirEntry));
            buf[idBlock + 1].blockOffset = b.next;
            buf[idBlock].value = b.e[CAP_HALF - 1].value;
            memcpy(buf[idBlock].key,b.e[CAP_HALF - 1].key,64);
            file.seekp(dirHead);
            ++dirNum;
            file.write(reinterpret_cast<char*>(buf),dirNum * sizeof(DirEntry));
            int cmp = memcmp(qk,buf[idBlock].key,65);
            write_info(dirNum,3);
            if(cmp > 0 || (cmp == 0 && value > buf[idBlock].value))
            {
                ++idBlock;
                off = buf[idBlock].blockOffset;
                b = newb;
            }
        }
        int l = 0, r = b.count;
        while(l<r)
        {
            int mid = (l+r) / 2;
            Entry ent = b.e[mid];
            int cmp = memcmp(qk,ent.key,65);
            if(cmp < 0 || (cmp == 0 && value < ent.value))
                r = mid;
            else if(cmp > 0 || (cmp == 0 && value > ent.value))
                l = mid + 1;
            else
                return;
        }
        memmove(b.e + l + 1,b.e + l,(b.count - l) * sizeof(Entry));
        memset(b.e + l,0,sizeof(Entry));
        memcpy(b.e[l].key,qk,65);
        b.e[l].value = value;
        ++b.count;
        writeBlock(b,off);
        if(l + 1 == b.count)
        {
            DirEntry d;
            readDir(d,idBlock);
            d.value = value;
            memcpy(d.key,qk,65);
            writeDir(d,idBlock);
        }
    }
    void find(const std::string& index)
    {
        int dirNum;
        get_info(dirNum,3);
        int idBlock = locateBlock(index,-1);
        if(idBlock == dirNum)
        {
            std::cout << "null\n";
            return;
        }
        DirEntry d;
        readDir(d,idBlock);
        Block b;
        char qk[65] = {};
        memcpy(qk,index.data(),std::min<size_t>(64,index.size()));
        int off = d.blockOffset;
        readBlock(b,off);
        int l = 0,r = b.count - 1;
        while(l<r)
        {
            int mid = (l+r) / 2;
            int cmp = memcmp(qk,b.e[mid].key,65);
            if(cmp > 0)
                l = mid + 1;
            else
                r = mid;
        }
        int idEntry = l;
        bool flag = false;
        while(true)
        {
            if(memcmp(qk,b.e[idEntry].key,65) != 0)
                break;
            if(!flag)
                flag = true;
            else
                std::cout << " ";
            std::cout << b.e[idEntry].value;
            ++idEntry;
            if(idEntry == b.count)
            {
                int newoff = b.next;
                if(newoff)
                {
                    readBlock(b,newoff);
                    idEntry = 0;
                }
                else
                    break;
            }
        }
        if(!flag)
            std::cout << "null\n";
        else
            std::cout << "\n";
    }
    void Delete(const std::string& index,int value)
    {
        int dirHead;
        int dirNum;
        get_info(dirHead,1);
        get_info(dirNum,3);
        int idBlock = locateBlock(index,value);
        if(idBlock == dirNum)
            return;
        DirEntry d;
        readDir(d,idBlock);
        Block b;
        char qk[65] = {};
        memcpy(qk,index.data(),std::min<size_t>(64,index.size()));
        int off = d.blockOffset;
        readBlock(b,off);
        int l = 0,r = b.count - 1;
        while(l<r)
        {
            int mid = (l+r) / 2;
            int cmp = memcmp(qk,b.e[mid].key,65);
            if(cmp > 0 || (cmp == 0 && value > b.e[mid].value))
                l = mid + 1;
            else
                r = mid;
        }
        if(memcmp(qk,b.e[l].key,65) == 0 && value == b.e[l].value)
        {
            for(int i = l;i < b.count - 1;++i)
                b.e[i] = b.e[i+1];
            memset(b.e + b.count - 1,0,sizeof(Entry));
            // delete dir
            if(b.count == 1)
            {
                DirEntry buf[dirNum + 1];
                file.seekg(dirHead);
                file.read(reinterpret_cast<char*>(buf),sizeof(buf));
                if(idBlock > 0)
                {
                    int offPrev = buf[idBlock - 1].blockOffset;
                    Block bPrev;
                    readBlock(bPrev,offPrev);
                    bPrev.next = b.next;
                    writeBlock(bPrev,offPrev);
                }
                else
                    write_info(b.next,2);
                memmove(buf + idBlock,buf + idBlock + 1,sizeof(DirEntry) * (dirNum - idBlock - 1));
                --dirNum;
                if(dirNum == 0)
                    write_info(16 + 1024 * sizeof(DirEntry),2);
                write_info(dirNum,3);
                memset(buf + dirNum,0,sizeof(DirEntry));
                file.seekp(dirHead);
                file.write(reinterpret_cast<char*>(buf),sizeof(buf));
            }
            else
            {
                --b.count;
                // the maximum changes
                if(b.count == l)
                {
                    memcpy(d.key,b.e[b.count - 1].key,65);
                    d.value = b.e[b.count - 1].value;
                    writeDir(d,idBlock);
                }
                writeBlock(b,off);
            }
        }
    }
};
int main()
{
    int T;
    Storage s("test.bin");
    std::cin>>T;
    std::string opt,index;
    int value;
    while(T--)
    {
        std::cin >> opt >> index;
        if(opt == "insert")
        {
            std::cin >> value;
            s.insert(index,value);
        }
        else if(opt == "find")
            s.find(index);
        else if(opt == "delete")
        {
            std::cin >> value;
            s.Delete(index,value);
        }
    }
    return 0;
}