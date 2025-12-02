#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <iomanip>
#include <cstdint>
#include <algorithm>
#include <map>
#include <sstream>
#include <conio.h>
#include <windows.h>

// 文件类型签名库
const std::map<std::vector<uint8_t>, std::string> FILE_SIGNATURES = {
    {{0xFF, 0xD8, 0xFF}, "JPEG image"},
    {{0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A}, "PNG image"},
    {{0x47, 0x49, 0x46, 0x38}, "GIF image"},
    {{0x42, 0x4D}, "BMP image"},
    {{0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x00}, "RAR archive"},
    {{0x1F, 0x8B, 0x08}, "GZIP archive"},
    {{0x50, 0x4B, 0x03, 0x04}, "ZIP archive"},
    {{0x7F, 0x45, 0x4C, 0x46}, "ELF executable"},
    {{0x4D, 0x5A}, "Windows PE executable"},
    {{0xCA, 0xFE, 0xBA, 0xBE}, "Mach-O executable"},
    {{0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00}, "XZ archive"},
    {{0x49, 0x54, 0x53, 0x46, 0x03, 0x00, 0x00, 0x00}, "ITunes backup"}
};

class HexViewer {
private:
    std::ifstream file;
    std::string filename;
    uint64_t file_size;
    uint64_t current_offset;
    int bytes_per_line;
    bool little_endian;
    int selected_byte;
    HANDLE console_handle;
    CONSOLE_SCREEN_BUFFER_INFO console_info;

    // 清除屏幕
    void clear_screen() {
        system("cls");
    }

    // 设置光标位置
    void set_cursor(int x, int y) {
        COORD coord;
        coord.X = x;
        coord.Y = y;
        SetConsoleCursorPosition(console_handle, coord);
    }

    // 获取控制台高度
    int get_console_height() {
        GetConsoleScreenBufferInfo(console_handle, &console_info);
        return console_info.srWindow.Bottom - console_info.srWindow.Top + 1;
    }

    // 获取控制台宽度
    int get_console_width() {
        GetConsoleScreenBufferInfo(console_handle, &console_info);
        return console_info.srWindow.Right - console_info.srWindow.Left + 1;
    }

    // 读取文件指定位置的数据
    std::vector<uint8_t> read_bytes(uint64_t offset, size_t count) {
        std::vector<uint8_t> buffer(count, 0);
        file.seekg(offset, std::ios::beg);
        file.read(reinterpret_cast<char*>(buffer.data()), count);
        size_t bytes_read = file.gcount();
        buffer.resize(bytes_read);
        return buffer;
    }

    // 转换为可打印的ASCII字符
    char to_ascii(uint8_t byte) {
        return (byte >= 0x20 && byte <= 0x7E) ? static_cast<char>(byte) : '.';
    }

    // 解析多字节数据
    template<typename T>
    T parse_value(const std::vector<uint8_t>& data, size_t offset) {
        if (offset + sizeof(T) > data.size()) {
            return 0;
        }

        T value = 0;
        if (little_endian) {
            for (size_t i = 0; i < sizeof(T); ++i) {
                reinterpret_cast<uint8_t*>(&value)[i] = data[offset + i];
            }
        } else {
            for (size_t i = 0; i < sizeof(T); ++i) {
                reinterpret_cast<uint8_t*>(&value)[sizeof(T) - 1 - i] = data[offset + i];
            }
        }
        return value;
    }

    // 识别文件类型
    std::string detect_file_type() {
        std::vector<uint8_t> header(16);
        std::streampos current_pos = file.tellg(); // 保存当前位置
        file.seekg(0);
        file.read(reinterpret_cast<char*>(header.data()), 16);
        size_t bytes_read = file.gcount();
        header.resize(bytes_read);
        file.seekg(current_pos); // 恢复当前位置

        for (const auto& pair : FILE_SIGNATURES) {
            const auto& sig = pair.first;
            if (header.size() >= sig.size() && 
                std::equal(sig.begin(), sig.end(), header.begin())) {
                return pair.second;
            }
        }
        return "Unknown file type";
    }

    // 搜索功能
    bool search_data(const std::vector<uint8_t>& search_data, uint64_t start_offset, uint64_t& found_offset) {
        const size_t BUFFER_SIZE = 4096;
        std::vector<uint8_t> buffer(BUFFER_SIZE);
        size_t search_pos = 0;

        file.seekg(start_offset);
        uint64_t current_pos = start_offset;

        while (current_pos < file_size) {
            size_t bytes_to_read = std::min(BUFFER_SIZE, static_cast<size_t>(file_size - current_pos));
            file.read(reinterpret_cast<char*>(buffer.data()), bytes_to_read);
            size_t bytes_read = file.gcount();

            for (size_t i = 0; i < bytes_read; ++i) {
                if (buffer[i] == search_data[search_pos]) {
                    search_pos++;
                    if (search_pos == search_data.size()) {
                        found_offset = current_pos + i - search_pos + 1;
                        return true;
                    }
                } else {
                    search_pos = 0;
                }
            }

            current_pos += bytes_read;
        }

        return false;
    }

public:
    HexViewer() : file_size(0), current_offset(0), bytes_per_line(16), little_endian(true), selected_byte(-1) {
        console_handle = GetStdHandle(STD_OUTPUT_HANDLE);
    }

    ~HexViewer() {
        if (file.is_open()) {
            file.close();
        }
    }

    bool open_file(const std::string& path) {
        file.open(path, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            return false;
        }

        file_size = file.tellg();
        file.seekg(0);
        filename = path;
        current_offset = 0;
        selected_byte = -1;
        return true;
    }

    void display() {
        clear_screen();
        int console_height = get_console_height();
        int data_lines = console_height - 6; // 预留标题和状态栏空间

        // 显示标题
        std::cout << "HexScope - Console Hex Viewer" << std::endl;
        std::cout << "File: " << filename << " | Size: " << file_size << " bytes | Type: " << detect_file_type() << std::endl;
        std::cout << "Endian: " << (little_endian ? "Little" : "Big") << " | Offset: 0x" << std::hex << current_offset << std::dec << std::endl;
        std::cout << "-" << std::string(80, '-') << std::endl;

        // 读取当前页的数据
        std::vector<uint8_t> data = read_bytes(current_offset, data_lines * bytes_per_line);

        // 显示数据行
        for (int line = 0; line < data_lines; ++line) {
            uint64_t line_offset = current_offset + line * bytes_per_line;
            if (line_offset >= file_size) {
                break;
            }

            // 显示偏移地址
            std::cout << std::setw(16) << std::setfill('0') << std::hex << line_offset << std::dec << std::setfill(' ');
            std::cout << "  ";

            // 显示十六进制数据
            int hex_start = 18;
            for (int i = 0; i < bytes_per_line; ++i) {
                size_t data_idx = line * bytes_per_line + i;
                if (data_idx < data.size()) {
                    if (selected_byte == static_cast<int>(data_idx)) {
                        SetConsoleTextAttribute(console_handle, BACKGROUND_RED | BACKGROUND_GREEN | BACKGROUND_BLUE | FOREGROUND_INTENSITY);
                    }
                    std::cout << std::setw(2) << std::setfill('0') << std::hex << static_cast<int>(data[data_idx]) << std::dec << std::setfill(' ');
                    SetConsoleTextAttribute(console_handle, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
                    if (i != bytes_per_line - 1) {
                        std::cout << " ";
                    }
                } else {
                    std::cout << "   ";
                }
            }

            std::cout << "  ";

            // 显示ASCII字符
            for (int i = 0; i < bytes_per_line; ++i) {
                size_t data_idx = line * bytes_per_line + i;
                if (data_idx < data.size()) {
                    if (selected_byte == static_cast<int>(data_idx)) {
                        SetConsoleTextAttribute(console_handle, BACKGROUND_RED | BACKGROUND_GREEN | BACKGROUND_BLUE | FOREGROUND_INTENSITY);
                    }
                    std::cout << to_ascii(data[data_idx]);
                    SetConsoleTextAttribute(console_handle, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
                } else {
                    std::cout << " ";
                }
            }

            std::cout << std::endl;
        }

        // 显示状态栏
        std::cout << "-" << std::string(80, '-') << std::endl;
        std::cout << "Navigation: [Up/Down] Scroll | [PgUp/PgDown] Page | [G] Go to | [E] Endian | [S] Search | [Q] Quit" << std::endl;

        // 显示数据解释（如果有选中的字节）
        if (selected_byte >= 0 && static_cast<size_t>(selected_byte) < data.size()) {
            std::cout << "Selected byte 0x" << std::hex << (current_offset + selected_byte) << std::dec << ": 0x" << std::hex << static_cast<int>(data[selected_byte]) << std::dec << " ('" << to_ascii(data[selected_byte]) << "')" << std::endl;
            
            // 显示不同类型的解释
            if (selected_byte + 1 <= static_cast<int>(data.size())) {
                uint8_t uint8_val = parse_value<uint8_t>(data, selected_byte);
                std::cout << "  8-bit: 0x" << std::hex << uint8_val << " (" << std::dec << uint8_val << ")" << std::endl;
            }
            
            if (selected_byte + 2 <= static_cast<int>(data.size())) {
                uint16_t uint16_val = parse_value<uint16_t>(data, selected_byte);
                std::cout << " 16-bit: 0x" << std::hex << uint16_val << " (" << std::dec << uint16_val << ")" << std::endl;
            }
            
            if (selected_byte + 4 <= static_cast<int>(data.size())) {
                uint32_t uint32_val = parse_value<uint32_t>(data, selected_byte);
                float float_val = parse_value<float>(data, selected_byte);
                std::cout << " 32-bit: 0x" << std::hex << uint32_val << " (" << std::dec << uint32_val << ")" << std::endl;
                std::cout << "  Float: " << std::fixed << std::setprecision(6) << float_val << std::endl;
            }
        }

        set_cursor(0, console_height - 1);
    }

    void navigate(char key) {
        int console_height = get_console_height();
        int data_lines = console_height - 6;
        uint64_t line_size = bytes_per_line;

        switch (key) {
            case 'w':
            case 72: // 上箭头
                if (current_offset >= line_size) {
                    current_offset -= line_size;
                }
                break;
            case 's':
            case 80: // 下箭头
                if (current_offset + line_size < file_size) {
                    current_offset += line_size;
                }
                break;
            case 73: // PageUp
                if (current_offset >= data_lines * line_size) {
                    current_offset -= data_lines * line_size;
                } else {
                    current_offset = 0;
                }
                break;
            case 81: // PageDown
                if (current_offset + data_lines * line_size < file_size) {
                    current_offset += data_lines * line_size;
                } else {
                    current_offset = file_size - (file_size % line_size);
                    if (current_offset == file_size && file_size > 0) {
                        current_offset -= line_size;
                    }
                }
                break;
            case 'g':
            case 'G': {
                std::string input;
                std::cout << "\nEnter offset (hex): 0x";
                std::cin >> input;
                
                try {
                    uint64_t new_offset = std::stoull(input, nullptr, 16);
                    if (new_offset < file_size) {
                        current_offset = new_offset - (new_offset % line_size);
                    } else {
                        std::cout << "Offset out of range!" << std::endl;
                        Sleep(1000);
                    }
                } catch (...) {
                    std::cout << "Invalid offset!" << std::endl;
                    Sleep(1000);
                }
                break;
            }
            case 'e':
            case 'E':
                little_endian = !little_endian;
                break;
            case 'f':
            case 'F': {
                std::string input;
                std::cout << "\nSearch (hex or string): ";
                std::cin >> input;
                
                std::vector<uint8_t> search_data;
                bool is_hex = true;
                
                // 检查是否为十六进制格式
                if (input.size() % 2 == 0) {
                    try {
                        for (size_t i = 0; i < input.size(); i += 2) {
                            uint8_t byte = static_cast<uint8_t>(std::stoul(input.substr(i, 2), nullptr, 16));
                            search_data.push_back(byte);
                        }
                    } catch (...) {
                        is_hex = false;
                    }
                } else {
                    is_hex = false;
                }
                
                // 如果不是十六进制，视为ASCII字符串
                if (!is_hex) {
                    search_data.assign(input.begin(), input.end());
                }
                
                uint64_t found_offset;
                if (search_data.size() > 0 && this->search_data(search_data, current_offset, found_offset)) {
                    current_offset = found_offset - (found_offset % bytes_per_line);
                    selected_byte = static_cast<int>(found_offset % bytes_per_line);
                } else {
                    std::cout << "Pattern not found!" << std::endl;
                    Sleep(1000);
                }
                break;
            }
        }
    }

    void run() {
        while (true) {
            display();
            
            // 等待用户输入
            char key = _getch();
            
            if (key == 'q' || key == 'Q') {
                break;
            }
            
            navigate(key);
        }
    }
};

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cout << "Usage: hex_viewer <filename>" << std::endl;
        return 1;
    }

    HexViewer viewer;
    if (!viewer.open_file(argv[1])) {
        std::cout << "Failed to open file: " << argv[1] << std::endl;
        return 1;
    }

    viewer.run();
    return 0;
}
