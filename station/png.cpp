// Portable, lossless export of the actual 400x300 RGB test framebuffer.
#include <cstdint>
#include <fstream>
#include <cassert>
#include <string>
#include <vector>
#include <zlib.h>
#include <iostream>

void word(std::ostream& out, uint32_t value) {
    for (int i = 3; i >= 0; --i) out.put(char(value >> (i * 8)));
}
void chunk(std::ostream& out, const std::string& name, const std::string& data) {
    word(out, data.size());
    const auto buf = name + data;
    out << buf;
    word(out, crc32(0, reinterpret_cast<const Bytef*>(buf.data()),buf.size()));
}
int main() {
    std::string line;
    std::getline(std::cin, line);
    assert(line == "P6");
    std::getline(std::cin, line);
    assert(line == "400 300");
    std::getline(std::cin, line);
    assert(line == "255");
    std::vector<Bytef> pixels(300 * 1201);
    for (int y = 0; y < 300; ++y)
        std::cin.read(reinterpret_cast<char*>(&pixels[1201*y+1]), 1200);
    assert(std::cin);
    uLongf n = compressBound(pixels.size());
    std::string compressed(n, 0);
    assert(compress(reinterpret_cast<Bytef*>(&compressed[0]),&n,pixels.data(),pixels.size())==Z_OK);
    compressed.resize(n);
    std::cout << "\211PNG\r\n\032\n";
    chunk(std::cout, "IHDR", std::string("\0\0\1\220\0\0\1\54\10\2\0\0\0",13));
    chunk(std::cout, "IDAT", compressed);
    chunk(std::cout, "IEND", "");
}
