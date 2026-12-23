struct MockStore {
  uint8_t data[8192]; int writes=0; bool reject=false;
  MockStore(){memset(data,0xff,sizeof(data));}
  unsigned length(){return sizeof(data);}
  template<class T> void put(int at,T &r){writes++;if(!reject) memcpy(data+at,&r,sizeof(T));}
  template<class T> void get(int at,T &r){memcpy(&r,data+at,sizeof(T));}
} EEPROM;
