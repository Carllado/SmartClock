struct Bus {
uint8_t d[16]={0x58,0x25,0x14,6,0x18,0x12,0x26},idx=0;
bool fail=false; bool ptr;int writes=0;
void begin(){}void setClock(unsigned long){} void beginTransmission(uint8_t){ptr=true;}
void write(uint8_t b){if(ptr){idx=b;ptr=false;}else{writes++;d[idx++]=b;}}
int endTransmission(bool=true){return 0;}int requestFrom(uint8_t,int len){return fail?0:len;}uint8_t read(){return d[idx++];}
} Wire;
