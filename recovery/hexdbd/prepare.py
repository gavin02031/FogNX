#!/usr/bin/env python3
"""Apply the HexDBD local inspection provider to the recovered runtime.
Includes the isolated HTTPS installer; no guest execution or APK modification.
"""
from pathlib import Path
import argparse
import struct
import subprocess
import tempfile

HEADER = r'''#pragma once
#include <cstdio>
#include <cstdint>
#include <string>
#include <sys/stat.h>
namespace foghex {
enum class Status { Missing, Invalid, Arm64 };
inline unsigned le16(const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8);}
inline uint64_t le64(const unsigned char* p){uint64_t v=0;for(int i=7;i>=0;--i)v=(v<<8)|p[i];return v;}
inline Status library(const std::string& path){
    struct stat st{};
    if(stat(path.c_str(),&st)!=0)return Status::Missing;
    if(!S_ISREG(st.st_mode)||st.st_size<64)return Status::Invalid;
    FILE* f=fopen(path.c_str(),"rb"); if(!f)return Status::Invalid;
    unsigned char b[64]{}; const size_t n=fread(b,1,sizeof b,f); fclose(f);
    if(n!=64||b[0]!=0x7f||b[1]!='E'||b[2]!='L'||b[3]!='F'||b[4]!=2||b[5]!=1||b[6]!=1||le16(b+16)!=3||le16(b+18)!=183||le16(b+52)!=64||le16(b+54)!=56)return Status::Invalid;
    const uint64_t off=le64(b+32),count=le16(b+56),size=uint64_t(st.st_size);
    if(!count||off<64||off>size||count>(size-off)/56)return Status::Invalid;
    return Status::Arm64;
}
inline const char* label(Status s){return s==Status::Arm64?"ARM64 ELF header valid":s==Status::Missing?"missing":"invalid or unsupported ELF";}
}
'''
PROVIDER = r'''
    // HexDBD is a separate provider; never feed its bootstrap APK to the DBD installer.
    const std::string hexApk="sdmc:/switch/FogNX/HexDBD.apk";
    struct stat hexStat{};
    if(stat(hexApk.c_str(),&hexStat)==0 && S_ISREG(hexStat.st_mode)){
        consoleInit(nullptr);
        padConfigureInput(1,HidNpadStyleSet_NpadStandard);
        PadState hexPad; padInitializeDefault(&hexPad);
        puts("FogNX provider selection");
        puts("A: Existing DBD Mobile runtime");
        puts("X: HexDBD install / inspect");
        puts("PLUS: Exit");
        consoleUpdate(nullptr);
        bool go=false, inspect=false;
        while(appletMainLoop()){
            padUpdate(&hexPad);
            auto k=padGetButtonsDown(&hexPad);
            if(k&HidNpadButton_Plus)break;
            if(k&HidNpadButton_X){inspect=true;break;}
            if(k&HidNpadButton_A){go=true;break;}
            consoleUpdate(nullptr);
        }
        if(inspect){
            printf("\x1b[2J\x1b[HHexDBD local compatibility check\n");
            const auto info=parseApk(hexApk);
            const bool recognized=info.packageName=="com.playdbd.app";
            printf("Package: %.100s\nVersion: %.64s\n",info.packageName.c_str(),info.versionName.c_str());
            puts(recognized?"Recognized HexDBD package ID (not signature verified).":"Unrecognized package ID; no payload inspected.");
            fogRecord(FogLog::Startup,"HexDBD package recognized=%d",int(recognized));
            if(recognized){
                const std::string payload="sdmc:/switch/FogNX/hexdbd/lib/";
                const char* names[]={"libarcrt.so","libgame.so","libUE4.so","libarcprobe.so","libp2pdl.so"};
                puts("Optional local library inventory:");
                for(auto name:names){
                    auto status=foghex::library(payload+name);
                    printf("%s: %s\n",name,foghex::label(status));
                    fogRecord(FogLog::Startup,"HexDBD inventory %s: %s",name,foghex::label(status));
                }
                puts("A: Fetch manifest and install game files");
                puts("PLUS: Exit without downloading");consoleUpdate(nullptr);
                bool download=false;
                while(appletMainLoop()){
                    padUpdate(&hexPad);auto k=padGetButtonsDown(&hexPad);
                    if(k&HidNpadButton_Plus)break;
                    if(k&HidNpadButton_A){download=true;break;}
                    consoleUpdate(nullptr);
                }
                if(download){
                    const std::string root="sdmc:/switch/FogNX/hexdbd";
                    const std::string ca="sdmc:/switch/FogNX/ca-bundle.pem";
                    struct stat caStat{};
                    std::string err;
                    if(stat(ca.c_str(),&caStat)!=0){err="Missing release CA bundle; install ca-bundle.pem";}
                    else if(R_FAILED(socketInitializeDefault())){err="Switch socket initialization failed";}
                    else {
                        if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK)err="curl initialization failed";
                        else {
                            auto progress=[](const char* name,uint64_t done,uint64_t total){
                                static uint64_t last=0;uint64_t now=armGetSystemTick();
                                if(!last||armTicksToNs(now-last)>250000000ULL){
                                    printf("\x1b[2J\x1b[HFogNX HexDBD HTTPS installation\n%.100s\n%llu / %llu MiB\nPLUS: Cancel\n",name,(unsigned long long)(done>>20),(unsigned long long)(total>>20));
                                    consoleUpdate(nullptr);last=now;
                                }
                                static PadState p;static bool ready=false;
                                if(!ready){padInitializeDefault(&p);ready=true;}
                                padUpdate(&p);return appletMainLoop()&&!(padGetButtonsDown(&p)&HidNpadButton_Plus);
                            };
                            foghexinstall::Plan plan;
                            if(foghexinstall::fetchManifest(root,ca,progress,plan,err)){
                                printf("\x1b[2J\x1b[HManifest accepted: %u files, %llu MiB\nA: Install    PLUS: Cancel\n",(unsigned)plan.files.size(),(unsigned long long)(plan.total>>20));consoleUpdate(nullptr);
                                bool install=false;
                                while(appletMainLoop()){
                                    padUpdate(&hexPad);auto k=padGetButtonsDown(&hexPad);
                                    if(k&HidNpadButton_Plus)break;
                                    if(k&HidNpadButton_A){install=true;break;}
                                    consoleUpdate(nullptr);
                                }
                                if(install&&foghexinstall::install(root,ca,plan,progress,err)){
                                    puts("\nAll manifest files downloaded and SHA-256 verified.");
                                    puts("Guest launch requires the separate HexDBD nativeBoot adapter.");
                                    for(const auto& entry:plan.files){
                                        auto leaf=entry.path.substr(entry.path.find_last_of('/')==std::string::npos?0:entry.path.find_last_of('/')+1);
                                        if(leaf=="libarcrt.so"||leaf=="libgame.so"||leaf=="libUE4.so"){
                                            auto result=foghex::library(root+"/"+entry.path);
                                            printf("%s: %s\n",leaf.c_str(),foghex::label(result));
                                            fogRecord(FogLog::Startup,"HexDBD installed %s: %s",leaf.c_str(),foghex::label(result));
                                        }
                                    }
                                    fogRecord(FogLog::Startup,"HexDBD payload verified; no guest execution attempted");
                                }else if(!install)err="Cancelled";
                            }
                            curl_global_cleanup();
                        }
                        socketExit();
                    }
                    if(!err.empty()){
                        printf("\nHexDBD: %.200s\n",err.c_str());fogRecord(FogLog::Startup,"HexDBD installer: %.200s",err.c_str());
                    }
                }
            }
            puts("PLUS: Exit"); consoleUpdate(nullptr);
            while(appletMainLoop()){
                padUpdate(&hexPad);
                if(padGetButtonsDown(&hexPad)&HidNpadButton_Plus)break;
                consoleUpdate(nullptr);
            }
        }
        consoleExit(nullptr);
        if(!go)return 0;
    }
'''
def apply(root):
    main = root / "source/main.cpp"
    header = root / "include/compat/fog_hex_probe.h"
    original = main.read_text()
    include = '#include "compat/fog_install.h"'
    anchor = '    const std::string gameDir="sdmc:/Viridite/games/com.netease.dbdena";'
    if original.count(include) != 1 or original.count(anchor) != 1 or header.exists():
        raise SystemExit("Unexpected recovered source layout; refusing overlay")
    header.write_text(HEADER)
    (root / "include/compat/fog_hex_install.h").write_text(Path(__file__).with_name("fog_hex_install.h").read_text())
    main.write_text(original.replace(include,include+'\n#include "compat/fog_hex_probe.h"\n#include "compat/fog_hex_install.h"',1).replace(anchor,PROVIDER+'\n'+anchor,1))

def test():
    with tempfile.TemporaryDirectory() as tmp:
        p=Path(tmp)
        (p/"fog_hex_probe.h").write_text(HEADER)
        (p/"test.cpp").write_text(r'''#include "fog_hex_probe.h"
#include <cassert>
int main(int argc,char** argv){
    assert(argc==7);
    using namespace foghex;
    assert(library(argv[1])==Status::Arm64);
    for(int i=2;i<6;++i)assert(library(argv[i])==Status::Invalid);
    assert(library(argv[6])==Status::Missing);
}''')
        h=bytearray(120)
        h[:7]=b'\x7fELF\x02\x01\x01'
        struct.pack_into('<HH',h,16,3,183)
        struct.pack_into('<Q',h,32,64)
        struct.pack_into('<HHH',h,52,64,56,1)
        (p/"valid").write_bytes(h)
        (p/"truncated").write_bytes(h[:64])
        wrong=bytearray(h);struct.pack_into('<H',wrong,18,62);(p/"wrong").write_bytes(wrong)
        wrong=bytearray(h);struct.pack_into('<Q',wrong,32,2**64-1);(p/"overflow").write_bytes(wrong)
        wrong=bytearray(h);wrong[5]=2;(p/"endian").write_bytes(wrong)
        subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(p/'test.cpp'),'-o',str(p/'test')],check=True)
        subprocess.run([str(p/'test')]+[str(p/n) for n in ('valid','truncated','wrong','overflow','endian','absent')],check=True)
        print("HexDBD ELF header regression passed")
if __name__ == "__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--apply",type=Path)
    parser.add_argument("--test",action="store_true")
    args=parser.parse_args()
    if args.test:test()
    if args.apply:apply(args.apply)
