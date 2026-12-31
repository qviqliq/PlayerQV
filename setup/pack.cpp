#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <compressapi.h>
#include <fstream>
#include <filesystem>
#include <vector>
#include <iostream>
using namespace std;
namespace fs=std::filesystem;
int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 1;
    ifstream in(fs::path(argv[1]),ios::binary|ios::ate);
    if(!in||in.tellg()<1)return 2;
    vector<BYTE> src(size_t(in.tellg()));in.seekg(0);
    if(!in.read((char*)src.data(),src.size()))return 3;
    COMPRESSOR_HANDLE codec{};
    if(!CreateCompressor(COMPRESS_ALGORITHM_LZMS,nullptr,&codec))return 4;
    vector<BYTE> dst(src.size()*2+65536);
    SIZE_T size=0;
    if(!Compress(codec,src.data(),src.size(),dst.data(),dst.size(),&size)){
        cerr<<"compression failed "<<GetLastError();return 5;
    }
    CloseCompressor(codec);
    ofstream out(fs::path(argv[2]),ios::binary);
    out.write((const char*)dst.data(),size);out.close();return out?0:6;
}
