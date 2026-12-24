/* Per-instance paint experiment, build 25480438. Engine C-API addresses were
   cross-checked against Armor Transmog 0.1.70's tm_paint_engine.c (it credits
   CowboyBingus's 0BSD Match Your Colors research). No Lua dependency.
   Never replace a material: keep its damage visibility and geometry textures. */
typedef struct PaintPair { uint32_t body, arm[2]; unsigned reported; float age; } PaintPair;
static PaintPair paintPairs[32];
static unsigned paintCount;
static _Thread_local PaintPair* paintSpawning;
static HfFn_SpawnEntity paintSpawnOriginal;
static HfMod* paintMod;
static float paintDue;
static int paintEngine,paintHook;
static uintptr_t paintGame;
static struct {
 uint8_t (*alive)(uint32_t);
 uint32_t (*meshes)(uint32_t);
 uint64_t (*mesh)(uint32_t,uint32_t);
 uint32_t (*materials)(uint64_t);
 uint64_t (*material)(uint64_t,uint32_t);
 void (*commit)(uint64_t);
 void (*set)(uint64_t,uint32_t,uint64_t);
 uint8_t (*canGet)(uint64_t,uint64_t);
 uint64_t (*get)(uint64_t,uint64_t);
} paintApi;
static int PaintRead(uintptr_t at,void* p,size_t n){return at>=0x10000&&at<0x800000000000ull&&HF_API(paintMod)->read(at,p,n)==0;}
static uintptr_t PaintPtr(uintptr_t at){uintptr_t p=0;return PaintRead(at,&p,8)?p:0;}
static uint32_t PaintUnit(uint32_t entity,uint64_t resource);
static uint64_t PaintSpawn(void* manager,uint32_t entity,uint64_t resource,const uint8_t* info,uint64_t a,uint64_t b){
 PaintPair* previous=paintSpawning;
 if(resource==walkerRef){
  unsigned slot=paintCount<32?paintCount++:32;
  if(slot==32&&paintEngine>0)for(unsigned i=0;i<32;i++)if(!PaintUnit(paintPairs[i].body,walkerRef)){slot=i;break;}
  if(slot<32){paintSpawning=&paintPairs[slot];*paintSpawning=(PaintPair){.body=entity};}
  else paintSpawning=NULL;
 }
 if(paintSpawning){if(resource==leftRef)paintSpawning->arm[0]=entity;if(resource==rightRef)paintSpawning->arm[1]=entity;}
 uint64_t result=paintSpawnOriginal(manager,entity,resource,info,a,b);
 if(resource==walkerRef){
  if(paintSpawning)HF_API(paintMod)->log(paintMod,"Paint spawn association: body %u, Scorcher %u, Epoch %u",entity,paintSpawning->arm[0],paintSpawning->arm[1]);
  paintSpawning=previous;
 }
 return result;
}
static int PaintOpen(void){
 uintptr_t exe=(uintptr_t)GetModuleHandleA(NULL);paintGame=(uintptr_t)GetModuleHandleA("game.dll");
 if(!exe||!paintGame)return 0;
 static const uint8_t expected[]={0x48,0x83,0xec,0x28,0x83,0xf9,0x01,0x0f,0x85};uint8_t code[sizeof expected];
 if(!PaintRead(exe+0xa4e50,code,sizeof code)||memcmp(code,expected,sizeof code))return -1;
 uintptr_t script=PaintPtr(paintGame+0x3326308);if(!script)return 0;
 uintptr_t unit=PaintPtr(script+24),mat=PaintPtr(script+40),mesh=PaintPtr(script+232);
 if(!unit||!mat||!mesh)return 0;
 typedef uintptr_t (*GetApi)(uint32_t);
 uintptr_t resource=((GetApi)(exe+0xa4e50))(5);if(!resource)return 0;
 struct {uintptr_t table;uint32_t at,rva;void** out;} f[]={
  {unit,1824,0x1feeb0,(void**)&paintApi.alive},{unit,424,0x200cd0,(void**)&paintApi.meshes},
  {unit,440,0x200d20,(void**)&paintApi.mesh},{mesh,8,0x344300,(void**)&paintApi.materials},
  {mesh,24,0x344350,(void**)&paintApi.material},{mesh,32,0x344360,(void**)&paintApi.commit},
  {mat,128,0x30f2b0,(void**)&paintApi.set},{resource,0x30,0xa0d30,(void**)&paintApi.canGet},
  {resource,0x40,0xa0df0,(void**)&paintApi.get}};
 for(unsigned i=0;i<sizeof f/sizeof*f;i++){
  uintptr_t p=PaintPtr(f[i].table+f[i].at);if(p!=exe+f[i].rva)return -1;*f[i].out=(void*)p;
 }
 return 1;
}
/* Reviewed entity map/descriptor layout, also used by HellForge event_polls.c.
   Resolve every tick; entity generations and resource identities must still match. */
static uint32_t PaintUnit(uint32_t entity,uint64_t resource){
 uintptr_t em=PaintPtr(paintGame+0x346bf98);uint8_t h[20];
 if(!em||!entity||!PaintRead(em+0xf1aeb0,h,sizeof h))return 0;
 uintptr_t buckets;uint32_t cap,empty,mult;
 memcpy(&buckets,h,8);memcpy(&cap,h+8,4);memcpy(&empty,h+12,4);memcpy(&mult,h+16,4);
 if(!cap||cap>1048576)return 0;
 uint32_t start=entity*mult;
 for(uint32_t i=0;i<cap&&i<4096;i++){
  uint32_t row[2];if(!PaintRead(buckets+8*(uintptr_t)((start+i)%cap),row,8)||row[0]==empty)return 0;
  if(row[0]!=entity)continue;
  if(row[1]>=0x100000)return 0;
  uint8_t d[24];uint64_t r;uint32_t named,unit;
  if(!PaintRead(em+0xf32f18+24*(uintptr_t)row[1],d,sizeof d))return 0;
  memcpy(&r,d,8);memcpy(&named,d+8,4);memcpy(&unit,d+12,4);
  return r==resource&&named==entity&&unit&&paintApi.alive(unit)?unit:0;
 }
 return 0;
}
static uint64_t PaintBinding(uint64_t material,uint32_t usage){
 uint32_t magic,count;uintptr_t rows;
 if(!PaintRead(material,&magic,4)||magic!=0xd92a8333||!PaintRead(material+24,&count,4)||count>64)return 0;
 rows=PaintPtr(material+32);if(!rows)return 0;
 for(uint32_t i=0;i<count;i++){
  uint32_t key;if(!PaintRead(rows+16*i,&key,4))return 0;
  if(key==usage){uintptr_t texture=PaintPtr(rows+16*i+8);uint32_t index;
   return texture&&PaintRead(texture,&index,4)&&(index&0xffffff)!=0xffffff?texture:0;
  }
 }
 return 0;
}
static uint64_t PaintTexture(uint64_t name){
 const uint64_t type=0xcd4238c6a0c69e32ull;
 return paintApi.canGet(type,name)?paintApi.get(type,name):0;
}
static __attribute__((unused)) int PaintIsHousing(uint64_t mask){
 static const uint64_t names[]={0xee5e71f16d809e17ull,0x0f947b5bff64ae45ull,0x407871d783b1751full};
 for(unsigned i=0;i<3;i++){uint64_t expected=PaintTexture(names[i]);if(expected&&mask==expected)return 1;}return 0;
}
static __attribute__((unused)) uint64_t PaintBodyMaterial(uint32_t unit){
 uint64_t mask=PaintTexture(0xda5f400071604b48ull);if(!mask)return 0;
 uint32_t n=paintApi.meshes(unit);if(n>64)return 0;
 for(uint32_t i=0;i<n;i++){
  uint64_t mesh=paintApi.mesh(unit,i);uint32_t m=paintApi.materials(mesh);if(m>64)continue;
  for(uint32_t j=0;j<m;j++){uint64_t material=paintApi.material(mesh,j);if(PaintBinding(material,0xc2eb8d6e)==mask)return material;}
 }
 return 0;
}
static __attribute__((unused)) unsigned PaintArm(uint32_t unit,uint64_t lut,uint64_t pattern){
 unsigned matched=0;uint32_t n=paintApi.meshes(unit);if(n>64)return 0;
 for(uint32_t i=0;i<n;i++){
  uint64_t mesh=paintApi.mesh(unit,i);uint32_t m=paintApi.materials(mesh);if(m>64)continue;int changed=0;
  for(uint32_t j=0;j<m;j++){
   uint64_t material=paintApi.material(mesh,j);
   if(!PaintIsHousing(PaintBinding(material,0xc2eb8d6e)))continue;
   if(PaintBinding(material,0x7e662968)!=lut){paintApi.set(material,0x7e662968,lut);changed=1;}
   if(pattern&&PaintBinding(material,0x81d4c49d)!=pattern){paintApi.set(material,0x81d4c49d,pattern);changed=1;}
   if(PaintBinding(material,0x7e662968)==lut&&(!pattern||PaintBinding(material,0x81d4c49d)==pattern))matched++;
  }
  if(changed)paintApi.commit(mesh);
 }
 return matched;
}
/* Flame Mortar approach: game-owned data-built LUTs, rebound after native
   customization on each private spawned unit. Never transfer the body's entire
   palette to dissimilar arm ID-mask rows or allocate renderer-owned buffers. */
static unsigned PaintParagon(uint32_t unit,int body){
 static const struct {uint64_t mask;const char* table;int body;} tables[]={
  {0xda5f400071604b48ull,NAME "paint/body",1},
  {0x694e1fb3316e8d5dull,NAME "paint/body_details",1},
  {0xee5e71f16d809e17ull,NAME "paint/scorcher_housing",0},
  {0x0f947b5bff64ae45ull,NAME "paint/scorcher_details",0},
  {0x407871d783b1751full,NAME "paint/epoch_housing",0}};
 unsigned matched=0;uint32_t n=paintApi.meshes(unit);if(n>64)return 0;
 uint64_t solid=PaintTexture(0xcf0cc31b981786c9ull);
 for(uint32_t i=0;i<n;i++){
  uint64_t mesh=paintApi.mesh(unit,i);uint32_t m=paintApi.materials(mesh);if(m>64)continue;int changed=0;
  for(uint32_t j=0;j<m;j++){
   uint64_t material=paintApi.material(mesh,j),mask=PaintBinding(material,0xc2eb8d6e);
   for(unsigned k=0;k<sizeof tables/sizeof*tables;k++){
    if(tables[k].body!=body)continue;
    uint64_t expected=PaintTexture(tables[k].mask);if(!expected||mask!=expected)continue;
    uint64_t lut=PaintTexture(HF_API(paintMod)->resource_hash(tables[k].table));if(!lut)break;
    if(PaintBinding(material,0x7e662968)!=lut){paintApi.set(material,0x7e662968,lut);changed=1;}
    if(solid&&PaintBinding(material,0x81d4c49d)!=solid){paintApi.set(material,0x81d4c49d,solid);changed=1;}
    if(PaintBinding(material,0x7e662968)==lut)matched++;
    break;
   }
  }
  if(changed)paintApi.commit(mesh);
 }
 return matched;
}
static void PaintTick(HfMod* mod,float dt){
 paintDue-=dt;if(paintDue>0)return;paintDue=.25f;
 if(!paintHook){
  if(!HF_API(mod)->hook_function||!HF_API(mod)->function||!HF_API(mod)->read)return;
  if(!hf_fn_SpawnEntity(mod))return;
  paintHook=hf_hook_SpawnEntity(mod,PaintSpawn,&paintSpawnOriginal,0)==0?1:-1;
  HF_API(mod)->log(mod,"Exosuit per-instance paint spawn hook %s",paintHook>0?"installed":"unavailable; paint left alone");
 }
 if(paintHook<1)return;
 if(!paintEngine){paintEngine=PaintOpen();if(paintEngine)HF_API(mod)->log(mod,"Exosuit paint engine %s",paintEngine>0?"verified":"unavailable: native API differs; paint left alone");}
 if(paintEngine<1)return;
 for(unsigned i=0;i<paintCount;i++){
  PaintPair* p=&paintPairs[i];p->age+=.25f;
  uint32_t body=PaintUnit(p->body,walkerRef);if(!body)continue;
  unsigned bodyMatches=PaintParagon(body,1);
  unsigned matches[2]={0};
  for(unsigned side=0;side<2;side++){uint32_t arm=PaintUnit(p->arm[side],side?rightRef:leftRef);if(arm)matches[side]=PaintParagon(arm,0);}
  if(!p->reported&&((bodyMatches&&matches[0]&&matches[1])||p->age>10)){
   HF_API(mod)->log(mod,"Paragon paint body %u: body materials %u, Scorcher %u, Epoch %u; %s",p->body,bodyMatches,matches[0],matches[1],bodyMatches&&matches[0]&&matches[1]?"private game-owned colour tables bound; visual check pending":"waiting for private tables/materials; no shared texture fallback");p->reported=1;
  }
 }
}
static void PaintInit(HfMod* mod){
 paintMod=mod;
}
