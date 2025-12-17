#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <vector>
#include <string>
#include <filesystem>
#include <fstream>
#include <windows.h>
#include <gdiplus.h>
#include <conio.h>

#pragma comment (lib,"Gdiplus.lib")

namespace fs = std::filesystem;
using namespace std;
using namespace Gdiplus;

int GetEncoderClsid(const WCHAR* format, CLSID* pClsid) {
    UINT  num = 0;
    UINT  size = 0;
    GetImageEncodersSize(&num, &size);
    if (size == 0) return -1;
    ImageCodecInfo* pImageCodecInfo = (ImageCodecInfo*)(malloc(size));
    if (pImageCodecInfo == NULL) return -1;
    GetImageEncoders(num, size, pImageCodecInfo);
    for (UINT j = 0; j < num; ++j) {
        if (wcscmp(pImageCodecInfo[j].MimeType, format) == 0) {
            *pClsid = pImageCodecInfo[j].Clsid;
            free(pImageCodecInfo);
            return j;
        }
    }
    free(pImageCodecInfo);
    return -1;
}

struct Pixel {
    unsigned char r, g, b, a;
};

void DecompressDXT5Block(const unsigned char* block, Pixel* buffer, int width, int x, int y) {
    unsigned char alpha0 = block[0];
    unsigned char alpha1 = block[1];
    const unsigned char* alphaBits = block + 2;
    unsigned short c0 = *(unsigned short*)(block + 8);
    unsigned short c1 = *(unsigned short*)(block + 10);
    unsigned int code = *(unsigned int*)(block + 12);

    unsigned char r0 = (c0 >> 11) & 0x1F;
    unsigned char g0 = (c0 >> 5) & 0x3F;
    unsigned char b0 = c0 & 0x1F;
    unsigned char r1 = (c1 >> 11) & 0x1F;
    unsigned char g1 = (c1 >> 5) & 0x3F;
    unsigned char b1 = c1 & 0x1F;

    r0 = (r0 << 3) | (r0 >> 2);
    g0 = (g0 << 2) | (g0 >> 4);
    b0 = (b0 << 3) | (b0 >> 2);
    r1 = (r1 << 3) | (r1 >> 2);
    g1 = (g1 << 2) | (g1 >> 4);
    b1 = (b1 << 3) | (b1 >> 2);

    Pixel colors[4];
    colors[0] = { r0, g0, b0, 255 };
    colors[1] = { r1, g1, b1, 255 };
    colors[2] = { (unsigned char)((2 * r0 + r1) / 3), (unsigned char)((2 * g0 + g1) / 3), (unsigned char)((2 * b0 + b1) / 3), 255 };
    colors[3] = { (unsigned char)((r0 + 2 * r1) / 3), (unsigned char)((g0 + 2 * g1) / 3), (unsigned char)((b0 + 2 * b1) / 3), 255 };

    unsigned char alphas[8];
    alphas[0] = alpha0;
    alphas[1] = alpha1;
    if (alpha0 > alpha1) {
        for (int i = 0; i < 6; ++i) alphas[2 + i] = (unsigned char)(((6 - i) * alpha0 + (1 + i) * alpha1) / 7);
    }
    else {
        for (int i = 0; i < 4; ++i) alphas[2 + i] = (unsigned char)(((4 - i) * alpha0 + (1 + i) * alpha1) / 5);
        alphas[6] = 0;
        alphas[7] = 255;
    }

    unsigned long long alphaIndices = 0;
    alphaIndices |= ((unsigned long long)alphaBits[0]);
    alphaIndices |= ((unsigned long long)alphaBits[1]) << 8;
    alphaIndices |= ((unsigned long long)alphaBits[2]) << 16;
    alphaIndices |= ((unsigned long long)alphaBits[3]) << 24;
    alphaIndices |= ((unsigned long long)alphaBits[4]) << 32;
    alphaIndices |= ((unsigned long long)alphaBits[5]) << 40;

    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 4; ++i) {
            int px = x + i;
            int py = y + j;
            if (px >= width) continue;
            
            int colorIndex = (code >> (2 * (4 * j + i))) & 0x03;
            int alphaIndex = (int)((alphaIndices >> (3 * (4 * j + i))) & 0x07);
            
            Pixel p = colors[colorIndex];
            p.a = alphas[alphaIndex];
            buffer[py * width + px] = p;
        }
    }
}

void ConvertBimageToPng(const string& inputFile) {
    ifstream f(inputFile, ios::binary);
    if (!f) {
        cout << "Failed to open " << inputFile << endl;
        return;
    }

    f.seekg(0x4);
    char magic[5] = { 0 };
    f.read(magic, 4);
    if (string(magic) != "BIM\x08") {
        cout << "Invalid BIMAGE file: " << inputFile << endl;
        return;
    }

    f.seekg(0xC);
    unsigned int width, height;
    f.read((char*)&width, 4);
    f.read((char*)&height, 4);

    f.seekg(0x3A);
    unsigned int dataSize;
    f.read((char*)&dataSize, 4);

    f.seekg(0x3E); 
    vector<unsigned char> data(dataSize);
    f.read((char*)data.data(), dataSize);
    f.close();

    vector<Pixel> pixels(width * height);
    int blockCountX = (width + 3) / 4;
    int blockCountY = (height + 3) / 4;

    for (int y = 0; y < blockCountY; ++y) {
        for (int x = 0; x < blockCountX; ++x) {
            int offset = (y * blockCountX + x) * 16;
            if (offset + 16 > dataSize) break;
            DecompressDXT5Block(data.data() + offset, pixels.data(), width, x * 4, y * 4);
        }
    }

    Bitmap bitmap(width, height, PixelFormat32bppARGB);
    BitmapData bmpData;
    Rect rect(0, 0, width, height);
    bitmap.LockBits(&rect, ImageLockModeWrite, PixelFormat32bppARGB, &bmpData);
    
    unsigned char* dest = (unsigned char*)bmpData.Scan0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Pixel p = pixels[y * width + x];
            int idx = y * bmpData.Stride + x * 4;
            dest[idx] = p.b;
            dest[idx + 1] = p.g;
            dest[idx + 2] = p.r;
            dest[idx + 3] = p.a;
        }
    }
    bitmap.UnlockBits(&bmpData);

    string outputFile = inputFile.substr(0, inputFile.find_last_of('.')) + ".png";
    wstring wOutputFile(outputFile.begin(), outputFile.end());
    CLSID pngClsid;
    if (GetEncoderClsid(L"image/png", &pngClsid) != -1) {
        bitmap.Save(wOutputFile.c_str(), &pngClsid, NULL);
    }

    cout << "Saved " << outputFile << endl;
}

void ConvertDdsToBimage(const string& inputFile) {
    ifstream f(inputFile, ios::binary);
    if (!f) {
        cout << "Failed to open " << inputFile << endl;
        return;
    }

    char magic[4];
    f.read(magic, 4);
    if (string(magic, 4) != "DDS ") {
        cout << "Invalid DDS file: " << inputFile << endl;
        return;
    }

    f.seekg(8);
    unsigned int height, width;
    f.read((char*)&height, 4);
    f.read((char*)&width, 4);

    f.seekg(128);
    vector<unsigned char> data((istreambuf_iterator<char>(f)), istreambuf_iterator<char>());
    f.close();

    string outputFile = inputFile.substr(0, inputFile.find_last_of('.')) + ".bimage";
    ofstream out(outputFile, ios::binary);
    
    unsigned int zero = 0;
    const char* bimMagic = "BIM\x08";
    unsigned int dataSize = (unsigned int)data.size();

    out.write((char*)&zero, 4);
    out.write(bimMagic, 4);
    out.write((char*)&zero, 4);
    out.write((char*)&width, 4);
    out.write((char*)&height, 4);
    
    char padding[38] = { 0 };
    out.write(padding, 38);
    
    out.write((char*)&dataSize, 4);
    out.write((char*)data.data(), dataSize);
    out.close();

    cout << "Converted " << inputFile << " to " << outputFile << endl;
}

void SetColor(int color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
}

int main() {
    GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);

    while (true) {
        system("cls");
        SetColor(11);
        cout << "Evil Within Font Tool - By Ameer Xoshnaw" << endl;
        cout << "---------------------------------------" << endl;
        SetColor(15);
        cout << "1. Extract All BIMAGE to PNG" << endl;
        cout << "2. Convert All DDS to BIMAGE" << endl;
        cout << "3. Selective Convert" << endl;
        cout << "4. Exit" << endl;
        cout << "Enter choice: ";

        char choice = _getch();
        cout << choice << endl;

        if (choice == '4') break;

        if (choice == '1') {
            for (const auto& entry : fs::directory_iterator(".")) {
                string path = entry.path().string();
                if (path.length() > 7 && path.substr(path.length() - 7) == ".bimage") {
                    ConvertBimageToPng(path);
                }
            }
            system("pause");
        }
        else if (choice == '2') {
            for (const auto& entry : fs::directory_iterator(".")) {
                string path = entry.path().string();
                if (path.length() > 4 && path.substr(path.length() - 4) == ".dds") {
                    ConvertDdsToBimage(path);
                }
            }
            system("pause");
        }
        else if (choice == '3') {
            vector<string> files;
            int index = 1;
            cout << "\nAvailable files:" << endl;
            for (const auto& entry : fs::directory_iterator(".")) {
                string path = entry.path().string();
                if (path.substr(path.length() - 7) == ".bimage" || path.substr(path.length() - 4) == ".dds") {
                    cout << index << ". " << path << endl;
                    files.push_back(path);
                    index++;
                }
            }
            if (files.empty()) {
                cout << "No compatible files found." << endl;
            } else {
                cout << "Enter file number: ";
                int fileIdx;
                cin >> fileIdx;
                if (fileIdx > 0 && fileIdx <= files.size()) {
                    string selected = files[fileIdx - 1];
                    if (selected.substr(selected.length() - 7) == ".bimage")
                        ConvertBimageToPng(selected);
                    else
                        ConvertDdsToBimage(selected);
                }
            }
            system("pause");
        }
    }

    GdiplusShutdown(gdiplusToken);
    return 0;
}

