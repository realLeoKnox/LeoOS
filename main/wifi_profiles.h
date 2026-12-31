#pragma once
#include "credentials.h"
enum { WIFI_SLOTS=6 };
typedef struct { uint32_t count; network_t entry[WIFI_SLOTS]; } WifiProfiles;

static inline bool profiles_valid(const WifiProfiles *p){
    if(!p->count || p->count>WIFI_SLOTS)return false;
    for(unsigned i=0;i<p->count;i++){
        if(!p->entry[i].ssid[0])return false;
        for(unsigned j=0;j<i;j++)
            if(!memcmp(p->entry[i].ssid,p->entry[j].ssid,32))return false;
    }
    return true;
}
// Called only after association and DHCP. Keep the newest successful network first.
static inline void profiles_promote(WifiProfiles *p,const network_t *verified){
    network_t item=*verified;
    unsigned i=0;
    while(i<p->count && memcmp(item.ssid,p->entry[i].ssid,32))i++;
    if(i==p->count){
        if(i<WIFI_SLOTS)p->count++;
        else i--;
    }
    memmove(p->entry+1,p->entry,i*sizeof item);
    p->entry[0]=item;
}
static inline int profile_next(unsigned current,unsigned count,bool boot){
    if(current+1<count)return (int)current+1;
    return boot?-1:0;
}
