#ifndef BOOKSTORE_BLOCKLIST_HPP
#define BOOKSTORE_BLOCKLIST_HPP

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

/*
 * 通用块状链表（磁盘）：BlockList<KeyLen, Value, CAP, DIR_CAP>
 *   - KeyLen : key 占用的字节数（右侧补 '\0'，有效字符最多 KeyLen-1 个）
 *   - Value  : 每条记录附带的值，必须是可平凡拷贝类型
 *   - CAP    : 每个数据块最多存多少条，必须为偶数
 *   - DIR_CAP: 目录区预留的目录项上限
 *
 * 全库按 (key, value) 字典升序存放。目录第 i 项记录「第 i 块内最大键」及其块偏移，
 * 目录项数就是块数，且目录顺序 == 链顺序 == 键升序。
 *
 * 文件布局：
 *   [4 个 int：dirHead, dataHead, dirNum, blockNum]        16 字节
 *   [目录区：DIR_CAP × sizeof(DirEntry)]                    定长预留
 *   [数据区：块 0、块 1、...]，块 = {count, next, Entry[CAP]}，追加分配
 *   next 为下一块的文件偏移，0 表示链尾。
 *
 * 容量约束：块数不超过 ceil(2n/CAP)，需要 2n/CAP <= DIR_CAP。
 * 例如 CAP=256、DIR_CAP=1024 时支持 n <= 131072 条。
 *
 * 典型用法（bookstore）：
 *   BlockList<21, int> idx_isbn("idx_isbn.dat");   // key=ISBN，value=图书记录偏移
 *   idx_isbn.insert(isbn, offset);
 */

template <size_t KeyLen, class Value = int, int CAP = 256, int DIR_CAP = 1024>
class BlockList {
public:
    struct Entry {
        char key[KeyLen];
        Value value;
    };

    struct DirEntry {
        char key[KeyLen];
        Value value;
        int blockOffset;
    };

    struct Block {
        int count;
        int next;  // 下一块的文件偏移，0 表示链尾
        Entry e[CAP];
    };

    static constexpr int kHeadBytes = 4 * static_cast<int>(sizeof(int));
    static constexpr int kDataHead = kHeadBytes + DIR_CAP * static_cast<int>(sizeof(DirEntry));

    explicit BlockList(const std::string& file_name) : file_name_(file_name) {
        bool need_init = true;
        std::error_code ec;
        if (std::filesystem::exists(file_name_, ec) && !ec) {
            auto size = std::filesystem::file_size(file_name_, ec);
            if (!ec && size >= static_cast<std::uintmax_t>(kHeadBytes)) need_init = false;
        }
        if (need_init) {
            std::ofstream out(file_name_, std::ios::binary | std::ios::trunc);
            int header[4] = {kHeadBytes, kDataHead, 0, 0};
            out.write(reinterpret_cast<const char*>(header), sizeof(header));
            out.close();
        }
        file_.open(file_name_, std::ios::in | std::ios::out | std::ios::binary);
    }

    ~BlockList() {
        if (file_.is_open()) file_.close();
    }

    BlockList(const BlockList&) = delete;
    BlockList& operator=(const BlockList&) = delete;

    // 插入 (key, value)；已存在完全相同的 (key, value) 时返回 false。
    bool insert(const std::string& key, const Value& value) {
        char k[KeyLen];
        make_key(k, key);

        int dirNum = info(3);
        if(dirNum >= DIR_CAP)
            return false;
        if (dirNum == 0) {
            Block b{};
            b.count = 1;
            b.next = 0;
            std::memcpy(b.e[0].key, k, KeyLen);
            b.e[0].value = value;
            allocate_block(kDataHead);
            write_block(b, kDataHead);

            DirEntry d{};
            std::memcpy(d.key, k, KeyLen);
            d.value = value;
            d.blockOffset = kDataHead;
            write_dir(d, 0);
            set_info(1, kHeadBytes);
            set_info(2, kDataHead);
            set_info(3, 1);
            return true;
        }

        int id = lower_bound_dir(k, value);
        if (id == dirNum) id = dirNum - 1;

        DirEntry d;
        read_dir(d, id);
        int off = d.blockOffset;
        Block b;
        read_block(b, off);

        if (b.count == CAP) {
            std::vector<DirEntry> dir(dirNum);
            read_dir_span(dir.data(), dirNum);

            Block r{};
            r.count = CAP / 2;
            r.next = b.next;
            std::memcpy(r.e, b.e + CAP / 2, sizeof(Entry) * static_cast<size_t>(CAP / 2));
            b.count = CAP / 2;

            int rOff = append_block(r);  // 右半追加到文件末尾
            b.next = rOff;
            write_block(b, off);

            // 目录右移一格：右半继承原 maxKey，左半改成新的末尾
            dir.insert(dir.begin() + id + 1, make_dir_entry(r.e[r.count - 1], rOff));
            dir[id] = make_dir_entry(b.e[b.count - 1], off);
            write_dir_span(dir.data(), static_cast<int>(dir.size()));
            set_info(3, static_cast<int>(dir.size()));

            if (cmp(k, value, b.e[b.count - 1].key, b.e[b.count - 1].value) > 0) {
                ++id;
                off = rOff;
                b = r;
            }
        }

        int l = 0, r = b.count;
        while (l < r) {
            int mid = l + (r - l) / 2;
            if (cmp(b.e[mid].key, b.e[mid].value, k, value) < 0)
                l = mid + 1;
            else
                r = mid;
        }
        if (l < b.count && cmp(b.e[l].key, b.e[l].value, k, value) == 0) return false;

        std::memmove(b.e + l + 1, b.e + l, sizeof(Entry) * static_cast<size_t>(b.count - l));
        std::memset(&b.e[l], 0, sizeof(Entry));
        std::memcpy(b.e[l].key, k, KeyLen);
        b.e[l].value = value;
        ++b.count;
        write_block(b, off);

        if (l + 1 == b.count) {  // 插到了块尾，maxKey 变了
            write_dir(make_dir_entry(b.e[b.count - 1], off), id);
        }
        return true;
    }

    // 删除 (key, value)；不存在时返回 false。
    bool erase(const std::string& key, const Value& value) {
        char k[KeyLen];
        make_key(k, key);

        int dirNum = info(3);
        if (dirNum == 0) return false;

        int id = lower_bound_dir(k, value);
        if (id == dirNum) id = dirNum - 1;

        DirEntry d;
        read_dir(d, id);
        int off = d.blockOffset;
        Block b;
        read_block(b, off);

        int l = 0, r = b.count;
        while (l < r) {
            int mid = l + (r - l) / 2;
            if (cmp(b.e[mid].key, b.e[mid].value, k, value) < 0)
                l = mid + 1;
            else
                r = mid;
        }
        if (l == b.count || cmp(b.e[l].key, b.e[l].value, k, value) != 0) return false;

        std::memmove(b.e + l, b.e + l + 1,
                     sizeof(Entry) * static_cast<size_t>(b.count - l - 1));
        --b.count;
        std::memset(&b.e[b.count], 0, sizeof(Entry));

        if (b.count > 0) {
            write_block(b, off);
            write_dir(make_dir_entry(b.e[b.count - 1], off), id);
            return true;
        }

        // 块空了：先摘链，再删目录项
        if (id > 0) {
            DirEntry prev;
            read_dir(prev, id - 1);
            Block pb;
            read_block(pb, prev.blockOffset);
            pb.next = b.next;
            write_block(pb, prev.blockOffset);
        }
        std::vector<DirEntry> dir(dirNum);
        read_dir_span(dir.data(), dirNum);
        std::memmove(dir.data() + id, dir.data() + id + 1,
                     sizeof(DirEntry) * static_cast<size_t>(dirNum - id - 1));
        --dirNum;
        write_dir_span(dir.data(), dirNum);
        set_info(3, dirNum);
        return true;
    }

    // 查找 key 对应的 value，仅适用于单射。
    // 不存在时返回空的 optional，调用方用 if (opt) 判断，再用 *opt 取值。
    std::optional<Value> find(const std::string& key) 
    {
        char k[KeyLen];
        make_key(k, key);

        int dirNum = info(3);
        if (dirNum == 0) return std::nullopt;

        int id = lower_bound_dir_key(k);
        if (id == dirNum) return std::nullopt;

        DirEntry d;
        read_dir(d, id);
        Block b;
        read_block(b, d.blockOffset);

        int p = 0, r = b.count;
        while (p < r) {
            int mid = p + (r - p) / 2;
            if (std::memcmp(b.e[mid].key, k, KeyLen) < 0)
                p = mid + 1;
            else
                r = mid;
        }
        while (true) 
        {
            if (p == b.count) {
                if (b.next == 0) break;
                read_block(b, b.next);
                p = 0;
                continue;
            }
            if (std::memcmp(b.e[p].key, k, KeyLen) != 0) break;
            return b.e[p].value;
        }
        return std::nullopt;
    }

    // 对 key 对应的所有 value 依次调用 f（value 升序），边遍历边处理，
    // 不需要把结果集攒进内存。适用于一键多值的情况，例如按作者、按关键字
    // 检索图书时直接输出，或边查边干别的。
    // 找不到时 f 不会被调用。
    template <class F>
    void find_all(const std::string& key, F&& f) {
        char k[KeyLen];
        make_key(k, key);

        int dirNum = info(3);
        if (dirNum == 0) return;

        int id = lower_bound_dir_key(k);
        if (id == dirNum) return;

        DirEntry d;
        read_dir(d, id);
        Block b;
        read_block(b, d.blockOffset);

        // 块内找第一个 key >= k 的位置
        int p = 0, r = b.count;
        while (p < r) {
            int mid = p + (r - p) / 2;
            if (std::memcmp(b.e[mid].key, k, KeyLen) < 0)
                p = mid + 1;
            else
                r = mid;
        }
        // 顺着链表往后扫，直到 key 变化
        while (true) {
            if (p == b.count) {
                if (b.next == 0) break;
                read_block(b, b.next);
                p = 0;
                continue;
            }
            if (std::memcmp(b.e[p].key, k, KeyLen) != 0) break;
            f(b.e[p].value);
            ++p;
        }
    }

    // 按全库顺序（key 升序，同 key 内 value 升序）遍历所有条目, 以函数f方法遍历所有value。
    // 例：show 无附加参数时遍历 idx_isbn，天然得到 ISBN 升序。
    template <class F>
    void for_each(F&& f) {
        int dirNum = info(3);
        for (int i = 0; i < dirNum; ++i) {
            DirEntry d;
            read_dir(d, i);
            Block b;
            read_block(b, d.blockOffset);
            for (int j = 0; j < b.count; ++j) f(b.e[j].value);
        }
    }

private:
    std::fstream file_;
    std::string file_name_;

    static void make_key(char (&dst)[KeyLen], const std::string& s) {
        std::memset(dst, 0, KeyLen);
        std::memcpy(dst, s.data(), std::min(s.size(), KeyLen - 1));
    }

    static int cmp(const char* ka, const Value& va, const char* kb, const Value& vb) {
        int c = std::memcmp(ka, kb, KeyLen);
        if (c != 0) return c;
        if (va < vb) return -1;
        if (vb < va) return 1;
        return 0;
    }

    static DirEntry make_dir_entry(const Entry& e, int off) {
        DirEntry d{};
        std::memcpy(d.key, e.key, KeyLen);
        d.value = e.value;
        d.blockOffset = off;
        return d;
    }

    int info(int n) {
        int v = 0;
        file_.clear();
        file_.seekg(static_cast<std::streamoff>(n - 1) * static_cast<int>(sizeof(int)));
        file_.read(reinterpret_cast<char*>(&v), sizeof(int));
        return v;
    }

    void set_info(int n, int v) {
        file_.clear();
        file_.seekp(static_cast<std::streamoff>(n - 1) * static_cast<int>(sizeof(int)));
        file_.write(reinterpret_cast<const char*>(&v), sizeof(int));
    }

    void read_dir(DirEntry& d, int id) {
        file_.clear();
        file_.seekg(kHeadBytes +
                    static_cast<std::streamoff>(id) * static_cast<int>(sizeof(DirEntry)));
        file_.read(reinterpret_cast<char*>(&d), sizeof(DirEntry));
    }

    void write_dir(const DirEntry& d, int id) {
        file_.clear();
        file_.seekp(kHeadBytes +
                    static_cast<std::streamoff>(id) * static_cast<int>(sizeof(DirEntry)));
        file_.write(reinterpret_cast<const char*>(&d), sizeof(DirEntry));
    }

    void read_dir_span(DirEntry* p, int n) {
        if (n <= 0) return;
        file_.clear();
        file_.seekg(kHeadBytes);
        file_.read(reinterpret_cast<char*>(p),
                   static_cast<std::streamsize>(n) * static_cast<std::streamsize>(sizeof(DirEntry)));
    }

    void write_dir_span(const DirEntry* p, int n) {
        if (n <= 0) return;
        file_.clear();
        file_.seekp(kHeadBytes);
        file_.write(reinterpret_cast<const char*>(p),
                    static_cast<std::streamsize>(n) * static_cast<std::streamsize>(sizeof(DirEntry)));
    }

    // 只读写前 count 条，避免每次搬动整个块
    void read_block(Block& b, int off) {
        file_.clear();
        file_.seekg(off);
        file_.read(reinterpret_cast<char*>(&b.count), static_cast<int>(sizeof(int)) * 2);
        file_.read(
            reinterpret_cast<char*>(b.e),
            static_cast<std::streamsize>(b.count) * static_cast<std::streamsize>(sizeof(Entry)));
    }

    void write_block(const Block& b, int off) {
        file_.clear();
        file_.seekp(off);
        file_.write(reinterpret_cast<const char*>(&b.count), static_cast<int>(sizeof(int)) * 2);
        file_.write(
            reinterpret_cast<const char*>(b.e),
            static_cast<std::streamsize>(b.count) * static_cast<std::streamsize>(sizeof(Entry)));
    }

    // 把文件撑到 off + sizeof(Block)，保证之后的追加不会写进本块未用到的尾部
    void allocate_block(int off) {
        file_.clear();
        file_.seekp(static_cast<std::streamoff>(off) + static_cast<int>(sizeof(Block)) - 1);
        char zero = 0;
        file_.write(&zero, 1);
    }

    int append_block(const Block& b) {
        file_.clear();
        file_.seekp(0, std::ios::end);
        int off = static_cast<int>(file_.tellp());
        allocate_block(off);
        write_block(b, off);
        return off;
    }

    // 第一个 maxKey >= (k, v) 的目录项下标，取值 [0, dirNum]
    int lower_bound_dir(const char* k, const Value& v) {
        int l = 0, r = info(3);
        while (l < r) {
            int mid = l + (r - l) / 2;
            DirEntry d;
            read_dir(d, mid);
            if (cmp(d.key, d.value, k, v) < 0)
                l = mid + 1;
            else
                r = mid;
        }
        return l;
    }

    // 只比较 key 的 lower_bound
    int lower_bound_dir_key(const char* k) {
        int l = 0, r = info(3);
        while (l < r) {
            int mid = l + (r - l) / 2;
            DirEntry d;
            read_dir(d, mid);
            if (std::memcmp(d.key, k, KeyLen) < 0)
                l = mid + 1;
            else
                r = mid;
        }
        return l;
    }
};

#endif  // BOOKSTORE_BLOCKLIST_HPP
