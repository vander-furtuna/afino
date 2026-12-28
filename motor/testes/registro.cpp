// runs the real install and remove code against a pretend registry
#include <map>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <memory>
using DWORD=uint32_t;using LSTATUS=int;using BYTE=uint8_t;
struct Node{std::map<std::u16string,std::pair<DWORD,std::vector<BYTE>>> v;std::map<std::u16string,std::shared_ptr<Node>> k;Node*up=nullptr;std::u16string name;};
using HKEY=Node*;Node*root=new Node;
#define HKEY_LOCAL_MACHINE root
enum{ERROR_SUCCESS=0,ERROR_FILE_NOT_FOUND=2,KEY_READ=1,KEY_WRITE=2,KEY_WOW64_64KEY=0,REG_OPTION_BACKUP_RESTORE=4,REG_CREATED_NEW_KEY=1,REG_SZ=1,REG_DWORD=4,REG_MULTI_SZ=7};
Node*walk(HKEY h,const char16_t*p,bool mk,DWORD*how){std::u16string s=p;size_t i=0;if(how)*how=2;while(i<=s.size()){size_t j=s.find(u'\\',i);if(j==s.npos)j=s.size();auto n=s.substr(i,j-i);auto&c=h->k;auto it=c.find(n);if(it==c.end()){if(!mk)return nullptr;auto x=std::make_shared<Node>();x->up=h;x->name=n;c[n]=x;if(how)*how=1;h=x.get();}else h=it->second.get();i=j+1;}return h;}
LSTATUS RegOpenKeyExW(HKEY h,const char16_t*p,int,int,HKEY*o){*o=walk(h,p,false,nullptr);return *o?0:2;}
LSTATUS RegCreateKeyExW(HKEY h,const char16_t*p,int,void*,int,int,void*,HKEY*o,DWORD*w){*o=walk(h,p,true,w);return 0;}
LSTATUS RegCloseKey(HKEY){return 0;}
LSTATUS RegQueryValueExW(HKEY h,const char16_t*n,void*,DWORD*t,BYTE*d,DWORD*z){auto i=h->v.find(n);if(i==h->v.end())return 2;if(t)*t=i->second.first;if(d)memcpy(d,i->second.second.data(),i->second.second.size());if(z)*z=i->second.second.size();return 0;}
LSTATUS RegSetValueExW(HKEY h,const char16_t*n,int,DWORD t,const BYTE*d,DWORD z){h->v[n]={t,{d,d+z}};return 0;}
LSTATUS RegDeleteValueW(HKEY h,const char16_t*n){return h->v.erase(n)?0:2;}
LSTATUS RegEnumKeyExW(HKEY h,DWORD i,char16_t*n,DWORD*z,void*,void*,void*,void*){if(i>=h->k.size())return 259;auto it=h->k.begin();std::advance(it,i);memcpy(n,it->first.c_str(),(it->first.size()+1)*2);*z=it->first.size();return 0;}
LSTATUS RegQueryInfoKeyW(HKEY h,void*,void*,void*,DWORD*k,void*,void*,DWORD*v,void*,void*,void*,void*){*k=h->k.size();*v=h->v.size();return 0;}
bool RegDeleteOpen(HKEY h){return h->up->k.erase(h->name);}
int _wcsicmp(const char16_t*a,const char16_t*b){for(;;++a,++b){auto l=[](char16_t c){return c>=u'A'&&c<=u'Z'?c+32:c;};if(l(*a)!=l(*b))return 1;if(!*a)return 0;}}
std::u16string to16(int n){auto s=std::to_string(n);return{s.begin(),s.end()};}
extern const char16_t kClsidText[]=u"{5DE68C57-4CDD-49FB-BAF7-BE72DCC82C9B}";
#include "trecho.inc"
std::string dump(Node*n,int d=0){std::string o;auto u=[](const std::u16string&s){return std::string(s.begin(),s.end());};for(auto&[k,v]:n->v){o+=std::string(d,' ')+u(k)+"="+std::to_string(v.first)+":";for(auto b:v.second)o+=std::to_string(b)+",";o+="\n";}for(auto&[k,c]:n->k){o+=std::string(d,' ')+"["+u(k)+"]\n"+dump(c.get(),d+1);}return o;}
int main(){int bad=0,runs=0;const std::u16string G=u"{4444}",O=u"{other}";
 // every mix of existing values: single 5,6,7 / list 13,14,15 / old 1 / modes / key missing / odd types / empty list
 for(int m=0;m<256;++m)for(int odd=0;odd<3;++odd)for(int stage:kStages){
  root->k.clear();Key k,x;{Key r;r.write(std::u16string(kRender)+u"\\"+G);}x.write(fxPath(O));x.setText(fx(7),u"{keep}");x.setList(fx(15),{u"{keep2}"});
  if(m){k.write(fxPath(G));int n=0;for(int f:{5,6,7})if(m>>n++&1)k.setText(fx(f),u"{one"+to16(f)+u"}");
   for(int f:{13,14,15})if(m>>n++&1){if(odd==0)k.setList(fx(f),{u"{a"+to16(f)+u"}",u"{b}"});else if(odd==1)k.setText(fx(f),u"{sz}");else k.setList(fx(f),{});}
   if(m>>n++&1)k.setText(fx(1),u"{old}");if(m>>n++&1)for(int f:{5,6,7})k.setList(kModes+to16(f),{u"{mode}"});}
  const auto before=dump(root);const Slot s=findSlot(G,stage);if(s!=Slot::Single&&s!=Slot::List)continue;++runs;
  // the same order as install: attach, detach, forget, then the next stage, then remove
  bool ok=attach(G,s,stage);ok=ok&&findSlot(G,7)==Slot::Ours;
  {Key c;c.read(fxPath(G));auto l=c.texts(fx(stage+8));if(s==Slot::List&&(m>>(stage-5)&1)&&!(m>>(stage-2)&1))ok=ok&&l.size()==2&&l[1]==kClsidText;}
  ok=ok&&detachAll();forget(G);
  const Slot s2=findSlot(G,6);if(s2==Slot::Single||s2==Slot::List){ok=ok&&attach(G,s2,6)&&detachAll();}
  root->k[u"SOFTWARE"]->k.erase(u"AfinoTeste");
  if(!ok||dump(root)!=before){++bad;if(bad<4)printf("DIFF m=%d odd=%d stage=%d ok=%d\n%s---\n%s\n",m,odd,stage,ok,before.c_str(),dump(root).c_str());}
 }
 printf("%d installs simulated, %d not restored\n",runs,bad);return bad!=0;}
