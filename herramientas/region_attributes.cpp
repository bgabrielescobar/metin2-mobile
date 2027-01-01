// Offline conversion of one 256 m x 256 m server_attr into the PC ATR grid.
#include <array>
#include <cstdint>
#include <fstream>
#include "minilzo.h"

int main(int argc,char** argv){
    if(argc!=3||lzo_init()!=LZO_E_OK)return 2;
    std::ifstream file(argv[1],std::ios::binary);
    std::array<uint32_t,2> size{};
    if(!file.read(reinterpret_cast<char*>(size.data()),8)||size[0]!=4||size[1]!=4)return 3;
    std::array<uint8_t,65536> cells{};
    for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){
        std::array<unsigned char,70000> bytes{};
        std::array<uint32_t,128*128> flags{};
        uint32_t len=0;
        if(!file.read(reinterpret_cast<char*>(&len),4)||!len||len>bytes.size()||
           !file.read(reinterpret_cast<char*>(bytes.data()),len))return 4;
        lzo_uint decoded=sizeof(flags);
        if(lzo1x_decompress_safe(bytes.data(),len,reinterpret_cast<unsigned char*>(flags.data()),&decoded,nullptr)!=LZO_E_OK||
           decoded!=sizeof(flags))return 5;
        for(unsigned j=0;j<128;++j)for(unsigned i=0;i<128;++i)
            cells[(64*y+j/2)*256+64*x+i/2]|=uint8_t(flags[j*128+i]);
    }
    if(file.peek()!=EOF)return 6;
    std::ofstream out(argv[2],std::ios::binary);
    const uint16_t header[]={2634,256,256};
    out.write(reinterpret_cast<const char*>(header),6);
    out.write(reinterpret_cast<const char*>(cells.data()),cells.size());
    return out?0:7;
}
