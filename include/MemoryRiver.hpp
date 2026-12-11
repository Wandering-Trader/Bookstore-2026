#ifndef BOOKSTORE_MEMORYRIVER_HPP
#define BOOKSTORE_MEMORYRIVER_HPP

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <type_traits>

/*
 * 定长记录的磁盘数组。
 *
 * 文件布局：
 *   [info_len 个 int 的头部][记录 0][记录 1]...
 *
 * write() 把一条记录追加到文件末尾，返回它的起始字节偏移；
 * read()/update() 用这个偏移直接定位，因此偏移永久有效（只追加、不移动）。
 *
 * 与前置作业版本的区别：
 *   1. 文件常开（构造打开、析构关闭），避免每条指令几百次 open/close；
 *   2. 文件不存在或长度不足头部时自动初始化，已存在的文件不会被截断；
 *   3. 每次读写前 clear()，一次 EOF 不会让整个流失效；
 *   4. write/update 的参数改成 const T&。
 */

template <class T, int info_len = 2>
class MemoryRiver {
public:

    static constexpr int kHeadBytes = info_len * static_cast<int>(sizeof(int));
    static constexpr int kSizeofT = static_cast<int>(sizeof(T));

    MemoryRiver() = default;

    explicit MemoryRiver(const std::string& file_name) { open(file_name); }

    ~MemoryRiver() { close(); }

    MemoryRiver(const MemoryRiver&) = delete;
    MemoryRiver& operator=(const MemoryRiver&) = delete;

    int offset_of(int i) const { return kHeadBytes + i * kSizeofT; }
    // 打开文件；不存在或长度不足头部时先初始化，已存在则原样保留。
    void open(const std::string& file_name) {
        close();
        file_name_ = file_name;
        if (!ensure_initialised()) return;
        file_.open(file_name_, std::ios::in | std::ios::out | std::ios::binary);
    }

    // 清空并重新初始化头部。用于需要从头开始的场合。
    void initialise(const std::string& file_name = "") {
        close();
        if (!file_name.empty()) file_name_ = file_name;
        if (file_name_.empty()) return;

        std::ofstream out(file_name_, std::ios::binary | std::ios::trunc);
        int zero = 0;
        for (int i = 0; i < info_len; ++i) {
            out.write(reinterpret_cast<const char*>(&zero), sizeof(int));
        }
        out.close();
        file_.open(file_name_, std::ios::in | std::ios::out | std::ios::binary);
    }

    void close() {
        if (file_.is_open()) file_.close();
    }

    bool is_open() const { return file_.is_open(); }

    // 读出第 n 个 int（1_base）。
    void get_info(int& tmp, int n) {
        if (n < 1 || n > info_len) return;
        file_.clear();
        file_.seekg(static_cast<std::streamoff>(n - 1) * static_cast<int>(sizeof(int)));
        file_.read(reinterpret_cast<char*>(&tmp), sizeof(int));
    }

    // 写入第 n 个 int（1_base）。
    void write_info(int tmp, int n) {
        if (n < 1 || n > info_len) return;
        file_.clear();
        file_.seekp(static_cast<std::streamoff>(n - 1) * static_cast<int>(sizeof(int)));
        file_.write(reinterpret_cast<const char*>(&tmp), sizeof(int));
    }

    // 追加一条记录，返回其起始偏移。
    int write(const T& t) {
        file_.clear();
        file_.seekp(0, std::ios::end);
        int index = static_cast<int>(file_.tellp());
        file_.write(reinterpret_cast<const char*>(&t), sizeof(T));
        return index;
    }

    // 读出偏移 index 处的记录。
    void read(T& t, int index) {
        file_.clear();
        file_.seekg(static_cast<std::streamoff>(index));
        file_.read(reinterpret_cast<char*>(&t), sizeof(T));
    }

    // 原地更新偏移 index 处的记录。
    void update(const T& t, int index) {
        file_.clear();
        file_.seekp(static_cast<std::streamoff>(index));
        file_.write(reinterpret_cast<const char*>(&t), sizeof(T));
    }

    int count() {
        file_.clear();
        file_.seekp(0, std::ios::end);
        std::streamoff endpos = file_.tellp();
        if (endpos < static_cast<std::streamoff>(kHeadBytes)) return 0;
        return static_cast<int>((endpos - kHeadBytes) / kSizeofT);
    }

    // 不回收空间，因此删除是空操作；保留此接口与前置作业一致。
    void Delete(int /*index*/) {}

private:
    std::fstream file_;
    std::string file_name_;

    // 文件不存在或小于头部时写一个干净的头部，返回是否可以继续打开。
    bool ensure_initialised() {
        if (file_name_.empty()) return false;

        bool need_init = true;
        std::error_code ec;
        if (std::filesystem::exists(file_name_, ec) && !ec) {
            auto size = std::filesystem::file_size(file_name_, ec);
            if (!ec && size >= static_cast<std::uintmax_t>(kHeadBytes)) need_init = false;
        }
        if (!need_init) return true;

        std::ofstream out(file_name_, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return false;
        int zero = 0;
        for (int i = 0; i < info_len; ++i) {
            out.write(reinterpret_cast<const char*>(&zero), sizeof(int));
        }
        out.close();
        return true;
    }
};

#endif  // BOOKSTORE_MEMORYRIVER_HPP
