#include "fog_hex_install.h"
#include <cassert>
#include <iostream>
using namespace foghexinstall;
std::string entry(std::string path="assets/test.bin",std::string url="https://cdn.hexdbd.com/a",std::string size="10"){
    return "{\"path\":\""+path+"\",\"size\":"+size+",\"sha256\":\""+std::string(64,'a')+"\",\"url\":\""+url+"\"}";
}
bool parse(const std::string& files,Plan& p){std::string err;return plan("{\"files\":["+files+"]}",p,err);}
int main(){
    Plan p;assert(parse(entry(),p)&&p.total==10&&p.files.size()==1);
    assert(!parse(entry("../test"),p));assert(!parse(entry("a/../b"),p));
    assert(!parse(entry("/absolute"),p));assert(!parse(entry("a.part"),p));
    assert(!parse(entry("a","http://cdn.hexdbd.com/a"),p));
    assert(!parse(entry("a","https://hexdbd.com.evil.net/a"),p));
    assert(!parse(entry("a","https://hexdbd.com/a","4294967296"),p));
    assert(!parse(entry("a","https://hexdbd.com/a","-1"),p));
    assert(!parse(entry("a")+","+entry("A"),p));
    assert(!parse(entry("a")+","+entry("a/b"),p));
    assert(!parse(entry("a/b")+","+entry("a"),p));
    std::string multi="{\"path\":\"libs/a.so\",\"size\":10,\"sha256\":\""+std::string(64,'a')+"\",\"partSize\":6,\"parts\":[\"https://cdn.hexdbd.com/1\",\"https://cdn.hexdbd.com/2\"]}";
    assert(parse(multi,p)&&p.files[0].urls.size()==2&&p.files[0].partSize==6);
    auto bad=multi;bad.replace(bad.find("\"partSize\":6"),12,"\"partSize\":1");assert(!parse(bad,p));
    std::string raw,err;Transfer t;t.memory=&raw;t.limit=3;
    char b[]="abcd";assert(write(b,1,2,&t)==2);assert(write(b,1,2,&t)==0);assert(raw=="ab");
    assert(!plan("{\"files\":[],\"files\":[]}",p,err));
    std::cout<<"HexDBD manifest and bounded stream tests passed\n";
}
