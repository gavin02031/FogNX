// FogNX independent HexDBD HTTPS installer. No guest execution.
#pragma once
#include <curl/curl.h>
#include "compat/sha256.h"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
namespace foghexinstall {
constexpr uint64_t MiB=1024*1024, MaxFile=0xffffffffULL, MaxTotal=32ULL*1024*MiB;
constexpr size_t MaxManifest=16*MiB;
struct Json {
    enum Kind { Nil, Text, Num, Obj, Arr, Bool } kind=Nil;
    std::string s;
    std::map<std::string,Json> obj;
    std::vector<Json> arr;
    const Json* get(const char* k) const { auto i=obj.find(k); return i==obj.end()?nullptr:&i->second; }
};
struct Parser {
    const std::string& b; size_t p=0, nodes=0;
    void ws(){while(p<b.size()&&(b[p]==' '||b[p]=='\r'||b[p]=='\n'||b[p]=='\t'))++p;}
    bool eat(char c){ws();if(p>=b.size()||b[p]!=c)return false;++p;return true;}
    bool str(std::string& out){
        if(!eat('"'))return false;
        while(p<b.size()){
            unsigned char c=b[p++];
            if(c=='"')return true;
            if(c<32)return false;
            if(c=='\\'){
                if(p==b.size())return false;
                c=b[p++];
                if(c=='"'||c=='\\'||c=='/'){}
                else if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';
                else if(c=='b')c='\b';else if(c=='f')c='\f';
                else if(c=='u'){
                    unsigned v=0;
                    for(int i=0;i<4;++i){if(p==b.size())return false; unsigned char x=b[p++];unsigned d=x>='0'&&x<='9'?x-'0':x>='a'&&x<='f'?x-'a'+10:x>='A'&&x<='F'?x-'A'+10:99;if(d>15)return false;v=v*16+d;}
                    if(v>=0xd800&&v<=0xdfff)return false;
                    if(v<128)c=v;
                    else {if(v<2048)out+=char(0xc0|(v>>6));else{out+=char(0xe0|(v>>12));out+=char(0x80|((v>>6)&63));}out+=char(0x80|(v&63));continue;}
                }else return false;
            }
            out+=char(c); if(out.size()>MaxManifest)return false;
        }return false;
    }
    bool value(Json& j,unsigned depth=0){
        ws();if(p==b.size()||depth>24||++nodes>300000)return false;
        char c=b[p];
        if(c=='"'){j.kind=Json::Text;return str(j.s);}
        if(c=='{'||c=='['){
            ++p;const bool object=c=='{';j.kind=object?Json::Obj:Json::Arr;char end=object?'}':']';
            if(eat(end))return true;
            do{
                Json child;std::string key;
                if(object&&(!str(key)||!eat(':')))return false;
                if(!value(child,depth+1))return false;
                if(object){if(!j.obj.emplace(key,std::move(child)).second)return false;}
                else j.arr.push_back(std::move(child));
                if(eat(end))return true;
            }while(eat(','));
            return false;
        }
        if(c=='-'||(c>='0'&&c<='9')){
            size_t start=p;if(c=='-')++p;
            if(p==b.size()||b[p]<'0'||b[p]>'9')return false;
            if(b[p]=='0')++p;else while(p<b.size()&&b[p]>='0'&&b[p]<='9')++p;
            if(p<b.size()&&b[p]=='.'){++p;size_t q=p;while(p<b.size()&&b[p]>='0'&&b[p]<='9')++p;if(q==p)return false;}
            if(p<b.size()&&(b[p]=='e'||b[p]=='E')){++p;if(p<b.size()&&(b[p]=='+'||b[p]=='-'))++p;size_t q=p;while(p<b.size()&&b[p]>='0'&&b[p]<='9')++p;if(q==p)return false;}
            j.kind=Json::Num;j.s=b.substr(start,p-start);return true;
        }
        for(const char* lit:{"null","true","false"}){std::string s=lit;if(b.compare(p,s.size(),s)==0){p+=s.size();j.kind=s=="null"?Json::Nil:Json::Bool;return true;}}
        return false;
    }
};
inline bool uintField(const Json* j,uint64_t& v){
    if(!j||j->kind!=Json::Num||j->s.empty())return false;
    v=0;for(char c:j->s){if(c<'0'||c>'9'||v>(UINT64_MAX-(c-'0'))/10)return false;v=v*10+c-'0';}return true;
}
inline bool txt(const Json* j,std::string& s){if(!j||j->kind!=Json::Text)return false;s=j->s;return true;}
inline std::string lower(std::string s){for(char& c:s)c=char(std::tolower((unsigned char)c));return s;}
inline bool pathOK(const std::string& s){
    if(s.empty()||s.size()>512||s.front()=='/'||s.back()=='/')return false;
    size_t start=0;while(start<s.size()){
        size_t n=s.find('/',start);if(n==std::string::npos)n=s.size();
        auto part=s.substr(start,n-start);
        if(part.empty()||part=="."||part==".."||part.back()=='.'||part.back()==' '||part.size()>240)return false;
        for(unsigned char c:part)if(c<32||c>=127||c==':'||c=='\\'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;
        auto l=lower(part);if(l=="manifest.json"||l=="install.complete"||(l.size()>=5&&l.substr(l.size()-5)==".part"))return false;
        start=n+1;
    }return true;
}
inline bool urlOK(const std::string& s){
    if(s.size()>4096||s.compare(0,8,"https://")!=0)return false;
    auto end=s.find('/',8);if(end==std::string::npos)return false;
    std::string host=lower(s.substr(8,end-8));
    bool allowed=false;for(std::string domain:{"hexdbd.com","playdbd.com"})if(host==domain||(host.size()>domain.size()+1&&host.compare(host.size()-domain.size()-1,domain.size()+1,"."+domain)==0))allowed=true;
    if(!allowed)return false;
    for(unsigned char c:s)if(c<=32||c>=127||c=='\\'||c=='#')return false;
    return true;
}
struct Entry{std::string path,hash;uint64_t size=0,partSize=0;std::vector<std::string> urls;};
struct Plan{std::vector<Entry> files;uint64_t total=0;};
inline bool plan(const std::string& raw,Plan& out,std::string& err){
    out=Plan{};Json root;Parser p{raw};
    if(raw.size()>MaxManifest||!p.value(root)||root.kind!=Json::Obj){err="invalid JSON";return false;}p.ws();
    auto files=root.get("files");
    if(p.p!=raw.size()||!files||files->kind!=Json::Arr||files->arr.empty()||files->arr.size()>30000){err="unsupported files array";return false;}
    std::set<std::string> paths,dirs;
    for(const auto& f:files->arr){
        Entry e;
        if(f.kind!=Json::Obj||!txt(f.get("path"),e.path)||!pathOK(e.path)||!txt(f.get("sha256"),e.hash)||!uintField(f.get("size"),e.size)||e.size>MaxFile||e.size>MaxTotal-out.total){err="invalid file path, size or hash / FAT32 limit";return false;}
        e.hash=lower(e.hash);if(e.hash.size()!=64||e.hash.find_first_not_of("0123456789abcdef")!=std::string::npos){err="invalid SHA-256";return false;}
        auto lp=lower(e.path);if(!paths.insert(lp).second||dirs.count(lp)){err="duplicate or conflicting path";return false;}
        for(size_t n=lp.find('/');n!=std::string::npos;n=lp.find('/',n+1)){auto d=lp.substr(0,n);if(paths.count(d)){err="file/directory conflict";return false;}dirs.insert(d);}
        auto parts=f.get("parts");std::string url;
        if(parts&&parts->kind!=Json::Nil){
            if(parts->kind!=Json::Arr||parts->arr.empty()||!uintField(f.get("partSize"),e.partSize)||!e.partSize||parts->arr.size()!=(e.size/e.partSize+(e.size%e.partSize!=0))){err="unsupported multipart layout";return false;}
            for(auto& item:parts->arr){if(!txt(&item,url)||!urlOK(url)){err="unsupported multipart HTTPS URL";return false;}e.urls.push_back(url);}
        }else{
            if(!txt(f.get("url"),url)||!urlOK(url)){err="unsupported file HTTPS URL";return false;}
            e.urls.push_back(url);e.partSize=e.size;
        }
        out.total+=e.size;out.files.push_back(std::move(e));
    }
    return true;
}
inline bool directory(const std::string& p){
    if(mkdir(p.c_str(),0777)==0)return true;
    struct stat s{};return errno==EEXIST&&stat(p.c_str(),&s)==0&&S_ISDIR(s.st_mode);
}
inline bool parents(const std::string& root,const std::string& path){
    for(size_t i=path.find('/');i!=std::string::npos;i=path.find('/',i+1))if(!directory(root+"/"+path.substr(0,i)))return false;
    return true;
}
using Progress=bool(*)(const char*,uint64_t,uint64_t);
struct Transfer{
    FILE* f=nullptr;std::string* memory=nullptr;Sha256Ctx* sha=nullptr;uint64_t limit=0,done=0,base=0,total=0;Progress progress=nullptr;const char* label="";
};
inline size_t write(char* ptr,size_t size,size_t n,void* opaque){
    auto& t=*static_cast<Transfer*>(opaque);
    if(size&&n>SIZE_MAX/size)return 0;
    size_t bytes=size*n;if(bytes>t.limit-t.done)return 0;
    if(t.f&&fwrite(ptr,1,bytes,t.f)!=bytes)return 0;
    if(t.memory)t.memory->append(ptr,bytes);
    if(t.sha)sha256Update(*t.sha,reinterpret_cast<uint8_t*>(ptr),bytes);
    t.done+=bytes;return bytes;
}
inline int tick(void* opaque,curl_off_t,curl_off_t,curl_off_t,curl_off_t){
    auto& t=*static_cast<Transfer*>(opaque);return t.progress&&!t.progress(t.label,t.base+t.done,t.total)?1:0;
}
inline bool get(const std::string& url,const std::string& ca,Transfer& t,std::string& err){
    if(!urlOK(url)){err="HTTPS URL outside supported domains";return false;}
    CURL* c=curl_easy_init();if(!c){err="curl init failed";return false;}
    curl_easy_setopt(c,CURLOPT_URL,url.c_str());
    curl_easy_setopt(c,CURLOPT_CAINFO,ca.c_str());
    curl_easy_setopt(c,CURLOPT_SSL_VERIFYPEER,1L);
    curl_easy_setopt(c,CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);
    curl_easy_setopt(c,CURLOPT_FAILONERROR,1L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,20L);
    curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,1024L);
    curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,60L);
    curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,write);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,&t);
    curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,tick);
    curl_easy_setopt(c,CURLOPT_XFERINFODATA,&t);
    curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
    curl_easy_setopt(c,CURLOPT_USERAGENT,"FogNX-HexDBD-Installer/0.1");
    auto rc=curl_easy_perform(c);long status=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);curl_easy_cleanup(c);
    if(rc!=CURLE_OK||status!=200){err=std::string("HTTPS request failed: ")+curl_easy_strerror(rc)+" HTTP "+std::to_string(status);return false;}
    return true;
}
inline bool validFile(const std::string& p,const Entry& e){
    struct stat s{};if(stat(p.c_str(),&s)!=0||!S_ISREG(s.st_mode)||uint64_t(s.st_size)!=e.size)return false;
    FILE* f=fopen(p.c_str(),"rb");if(!f)return false;
    Sha256Ctx sha;sha256Init(sha);uint8_t b[32768];uint64_t n=0;size_t k;
    while((k=fread(b,1,sizeof b,f))!=0){n+=k;sha256Update(sha,b,k);}
    bool ok=!ferror(f)&&n==e.size;fclose(f);return ok&&sha256FinalHex(sha)==e.hash;
}
inline bool atomicText(const std::string& p,const std::string& text){
    auto tmp=p+".part";FILE* f=fopen(tmp.c_str(),"wb");if(!f)return false;
    bool ok=fwrite(text.data(),1,text.size(),f)==text.size()&&fflush(f)==0;
    if(fclose(f)!=0)ok=false;
    if(ok&&rename(tmp.c_str(),p.c_str())==0)return true;
    remove(tmp.c_str());return false;
}
inline bool fetchManifest(const std::string& root,const std::string& ca,Progress progress,Plan& out,std::string& err){
    if(!directory(root)){err="cannot create HexDBD directory";return false;}
    std::string raw;Transfer t;t.memory=&raw;t.limit=MaxManifest;t.total=MaxManifest;t.progress=progress;t.label="Fetching manifest";
    if(!get("https://hexdbd.com/app/manifest.json",ca,t,err))return false;
    // Save only the public response, even if the schema is unsupported, for manual inspection.
    if(!atomicText(root+"/manifest.json",raw)){err="cannot save manifest";return false;}
    return plan(raw,out,err);
}
inline bool install(const std::string& root,const std::string& ca,const Plan& p,Progress progress,std::string& err){
    std::vector<bool> ready;uint64_t need=0,done=0;
    for(const auto& e:p.files){
        if(progress&&!progress("Checking existing files",done,p.total)){err="cancelled";return false;}
        bool ok=validFile(root+"/"+e.path,e);ready.push_back(ok);
        if(ok)done+=e.size;else need+=e.size;
    }
    struct statvfs fs{};
    if(statvfs(root.c_str(),&fs)!=0||need+64*MiB>uint64_t(fs.f_bavail)*fs.f_frsize){err="insufficient or unavailable SD free-space information";return false;}
    for(size_t i=0;i<p.files.size();++i){
        if(ready[i])continue;
        const auto& e=p.files[i];if(!parents(root,e.path)){err="cannot create file directory";return false;}
        auto dst=root+"/"+e.path,tmp=dst+".part";FILE* f=fopen(tmp.c_str(),"wb");if(!f){err="cannot create temporary file";return false;}
        Sha256Ctx sha;sha256Init(sha);uint64_t partDone=0;bool ok=true;
        for(const auto& url:e.urls){
            Transfer t;t.f=f;t.sha=&sha;t.limit=std::min(e.partSize,e.size-partDone);t.base=done+partDone;t.total=p.total;t.progress=progress;t.label=e.path.c_str();
            if(!get(url,ca,t,err)||t.done!=t.limit){if(err.empty())err="download size mismatch";ok=false;break;}
            partDone+=t.done;
        }
        if(fflush(f)!=0)ok=false;
        if(fclose(f)!=0)ok=false;
        if(!ok||partDone!=e.size||sha256FinalHex(sha)!=e.hash){remove(tmp.c_str());if(err.empty())err="download size or SHA-256 mismatch / write failure";return false;}
        if(rename(tmp.c_str(),dst.c_str())!=0){remove(tmp.c_str());err="cannot commit verified file";return false;}
        done+=e.size;
    }
    return true;
}
}
