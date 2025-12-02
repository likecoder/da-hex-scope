#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include <algorithm>
#include <conio.h>
#include <windows.h>

// 缺少的控制台颜色定义
#ifndef FOREGROUND_WHITE
#define FOREGROUND_WHITE (FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE)
#endif

using namespace std;

// 字节序枚举
enum class Endianness {
    LittleEndian,
    BigEndian
};

// 文件签名数据库
const map<vector<uint8_t>, string> FILE_SIGNATURES = {
    {{0x42, 0x4D}, "BMP Image File"},
    {{0x47, 0x49, 0x46, 0x38, 0x37, 0x61}, "GIF Image File (87a)"},
    {{0x47, 0x49, 0x46, 0x38, 0x39, 0x61}, "GIF Image File (89a)"},
    {{0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A}, "PNG Image File"},
    {{0xFF, 0xD8, 0xFF}, "JPEG Image File"},
    {{0x41, 0x43, 0x31, 0x30}, "PKZIP Archive File"},
    {{0x50, 0x4B, 0x03, 0x04}, "ZIP Archive File"},
    {{0x1F, 0x8B, 0x08}, "GZIP Compressed File"},
    {{0x7F, 0x45, 0x4C, 0x46}, "ELF Executable File"},
    {{0x4D, 0x5A}, "Windows PE Executable File"},
    {{0xCA, 0xFE, 0xBA, 0xBE}, "Mach-O Binary File (32-bit)"},
    {{0xCF, 0xFA, 0xED, 0xFE}, "Mach-O Binary File (64-bit)"}
};

class HexViewer {
private:
    fstream file;
    string filename;
    uint64_t fileSize = 0;
    uint64_t currentOffset = 0;
    uint32_t bytesPerLine = 16;
    uint32_t screenLines = 24;
    Endianness endianness = Endianness::LittleEndian;
    size_t selectedByte = 0;
    
    // 获取控制台窗口大小
    void getConsoleSize(int& width, int& height) {
        CONSOLE_SCREEN_BUFFER_INFO csbi;
        GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi);
        width = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        height = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        screenLines = height - 6; // 预留标题和状态栏空间
    }
    
    // 设置控制台光标位置
    void setCursorPosition(int x, int y) {
        COORD coord;
        coord.X = x;
        coord.Y = y;
        SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
    }
    
    // 隐藏控制台光标
    void hideCursor() {
        CONSOLE_CURSOR_INFO cursorInfo;
        GetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &cursorInfo);
        cursorInfo.bVisible = false;
        SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &cursorInfo);
    }
    
    // 识别文件类型
    string detectFileType() {
        vector<uint8_t> signature(16);
        file.seekg(0);
        file.read(reinterpret_cast<char*>(signature.data()), signature.size());
        file.seekg(currentOffset);
        
        for (const auto& entry : FILE_SIGNATURES) {
            const auto& sig = entry.first;
            if (signature.size() >= sig.size()) {
                bool match = true;
                for (size_t i = 0; i < sig.size(); ++i) {
                    if (signature[i] != sig[i]) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    return entry.second;
                }
            }
        }
        return "Unknown File Type";
    }
    
    // 读取指定偏移的数据块
    vector<uint8_t> readDataBlock(uint64_t offset, size_t size) {
        vector<uint8_t> data(size);
        file.seekg(offset);
        streamsize bytesRead = file.read(reinterpret_cast<char*>(data.data()), size).gcount();
        data.resize(bytesRead);
        return data;
    }
    
    // 解析多字节数据
    template<typename T>
    T readValue(const vector<uint8_t>& data, size_t offset) {
        if (offset + sizeof(T) > data.size()) {
            return 0;
        }
        
        T value = 0;
        if (endianness == Endianness::LittleEndian) {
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
    
    // 渲染界面
    void renderInterface() {
        system("cls");
        
        // 渲染标题栏
        cout << "=== HexScope - Console Hex Viewer ===" << endl;
        cout << "File: " << filename << " | Size: " << fileSize << " bytes | Type: " << detectFileType() << endl;
        cout << "Endianness: " << (endianness == Endianness::LittleEndian ? "Little Endian" : "Big Endian") << endl;
        cout << "----------------------------------------" << endl;
        
        // 读取当前屏幕需要显示的数据
        vector<uint8_t> data = readDataBlock(currentOffset, bytesPerLine * screenLines);
        
        // 渲染十六进制视图
        for (size_t line = 0; line < screenLines; ++line) {
            uint64_t lineOffset = currentOffset + line * bytesPerLine;
            if (lineOffset >= fileSize) break;
            
            // 偏移地址
            cout << setw(16) << setfill('0') << hex << uppercase << lineOffset << dec << setfill(' ') << "  ";
            
            // 十六进制数据
            for (size_t col = 0; col < bytesPerLine; ++col) {
                size_t idx = line * bytesPerLine + col;
                if (idx < data.size()) {
                    if (selectedByte == idx) {
                        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), BACKGROUND_RED | FOREGROUND_WHITE);
                    }
                    cout << setw(2) << setfill('0') << hex << uppercase << static_cast<int>(data[idx]) << dec << setfill(' ') << " ";
                    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
                    
                    if (col == 7) cout << " "; // 中间分隔
                } else {
                    cout << "   ";
                }
            }
            
            cout << " ";
            
            // ASCII字符
            for (size_t col = 0; col < bytesPerLine; ++col) {
                size_t idx = line * bytesPerLine + col;
                if (idx < data.size()) {
                    uint8_t c = data[idx];
                    if (selectedByte == idx) {
                        SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), BACKGROUND_RED | FOREGROUND_WHITE);
                    }
                    cout << (isprint(c) ? static_cast<char>(c) : '.');
                    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
                }
            }
            
            cout << endl;
        }
        
        cout << "----------------------------------------" << endl;
        
        // 渲染数据解释侧边栏
        if (!data.empty() && selectedByte < data.size()) {
            uint8_t byteValue = data[selectedByte];
            cout << "Selected Byte Offset: 0x" << hex << uppercase << (currentOffset + selectedByte) << dec << endl;
            cout << "8-bit: 0x" << hex << uppercase << static_cast<int>(byteValue) << " (" << static_cast<int>(byteValue) << ")" << dec << endl;
            
            if (selectedByte + 1 < data.size()) {
                uint16_t uint16Val = readValue<uint16_t>(data, selectedByte);
                cout << "16-bit: 0x" << hex << uppercase << uint16Val << " (" << uint16Val << ")" << dec << endl;
            }
            
            if (selectedByte + 3 < data.size()) {
                uint32_t uint32Val = readValue<uint32_t>(data, selectedByte);
                float floatVal = readValue<float>(data, selectedByte);
                cout << "32-bit: 0x" << hex << uppercase << uint32Val << " (" << uint32Val << ")" << dec << endl;
                cout << "Float: " << fixed << setprecision(6) << floatVal << endl;
            }
        }
        
        // 状态栏
        cout << "----------------------------------------" << endl;
        cout << "Controls: ↑ ↓ Move Selection | PgUp/PgDn Scroll | G GoTo | E Swap Endian | F Find | Q Quit" << endl;
    }
    
    // 处理用户输入
    void handleInput() {
        int key = _getch();
        
        if (key == 0 || key == 0xE0) {
            key = _getch();
            switch (key) {
                case 72: // 上箭头
                    if (selectedByte >= bytesPerLine) {
                        selectedByte -= bytesPerLine;
                    } else if (currentOffset > 0) {
                        currentOffset = max(static_cast<int64_t>(currentOffset) - static_cast<int64_t>(bytesPerLine), 0LL);
                    }
                    break;
                case 80: // 下箭头
                    if (selectedByte + bytesPerLine < bytesPerLine * screenLines) {
                        selectedByte += bytesPerLine;
                    } else {
                        currentOffset = min(currentOffset + bytesPerLine, fileSize);
                    }
                    break;
                case 73: // PgUp
                    currentOffset = max(static_cast<int64_t>(currentOffset) - static_cast<int64_t>(bytesPerLine * screenLines), 0LL);
                    selectedByte = 0;
                    break;
                case 81: // PgDn
                    currentOffset = min(currentOffset + bytesPerLine * screenLines, fileSize);
                    selectedByte = 0;
                    break;
            }
        } else {
            switch (tolower(key)) {
                case 'q':
                    exit(0);
                    break;
                case 'e':
                    endianness = (endianness == Endianness::LittleEndian) ? Endianness::BigEndian : Endianness::LittleEndian;
                    break;
                case 'g': {
                    cout << endl << "Enter offset (hex): 0x";
                    string hexStr;
                    cin >> hexStr;
                    try {
                        uint64_t offset = stoull(hexStr, nullptr, 16);
                        if (offset < fileSize) {
                            currentOffset = offset - (offset % bytesPerLine);
                            selectedByte = offset % bytesPerLine;
                        } else {
                            cout << "Offset exceeds file size!" << endl;
                            Sleep(1000);
                        }
                    } catch (...) {
                        cout << "Invalid offset!" << endl;
                        Sleep(1000);
                    }
                    break;
                }
                case 'f': {
                    cout << endl << "Enter search string (hex or ascii): ";
                    string searchStr;
                    cin >> searchStr;
                    
                    vector<uint8_t> searchBytes;
                    bool isHex = true;
                    
                    if (searchStr.size() % 2 == 0) {
                        try {
                            for (size_t i = 0; i < searchStr.size(); i += 2) {
                                uint8_t byte = stoi(searchStr.substr(i, 2), nullptr, 16);
                                searchBytes.push_back(byte);
                            }
                        } catch (...) {
                            isHex = false;
                        }
                    } else {
                        isHex = false;
                    }
                    
                    if (!isHex) {
                        for (char c : searchStr) {
                            searchBytes.push_back(static_cast<uint8_t>(c));
                        }
                    }
                    
                    if (!searchBytes.empty()) {
                        uint64_t searchPos = currentOffset + selectedByte;
                        bool found = false;
                        
                        file.seekg(searchPos);
                        vector<uint8_t> buffer(4096);
                        
                        while (file) {
                            file.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
                            streamsize bytesRead = file.gcount();
                            
                            for (streamsize i = 0; i < bytesRead - static_cast<streamsize>(searchBytes.size()) + 1; ++i) {
                                bool match = true;
                                for (size_t j = 0; j < searchBytes.size(); ++j) {
                                    if (buffer[i + j] != searchBytes[j]) {
                                        match = false;
                                        break;
                                    }
                                }
                                if (match) {
                                    currentOffset = (searchPos + i) - ((searchPos + i) % bytesPerLine);
                                    selectedByte = (searchPos + i) % bytesPerLine;
                                    found = true;
                                    break;
                                }
                            }
                            
                            if (found) break;
                            searchPos += bytesRead - searchBytes.size() + 1;
                        }
                        
                        if (!found) {
                            cout << "Search string not found!" << endl;
                            Sleep(1000);
                        }
                    }
                    break;
                }
            }
        }
        
        // 确保选中的字节在有效范围内
        vector<uint8_t> currentData = readDataBlock(currentOffset, bytesPerLine * screenLines);
        selectedByte = min(selectedByte, currentData.size() - 1);
    }
    
public:
    HexViewer(const string& fname) : filename(fname) {
        file.open(fname, ios::binary | ios::in);
        if (!file.is_open()) {
            cerr << "Failed to open file: " << fname << endl;
            exit(1);
        }
        
        // 获取文件大小
        file.seekg(0, ios::end);
        fileSize = file.tellg();
        file.seekg(0);
        
        // 初始化控制台
        hideCursor();
        int w, h;
        getConsoleSize(w, h);
    }
    
    void run() {
        while (true) {
            renderInterface();
            handleInput();
        }
    }
};

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cout << "Usage: hexscope <filename>" << endl;
        return 1;
    }
    
    try {
        HexViewer viewer(argv[1]);
        viewer.run();
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }
    
    return 0;
}
