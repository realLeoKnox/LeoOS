#include <assert.h>
#include "wifi_profiles.h"
int main(void){
    WifiProfiles p={0};
    assert(!profiles_valid(&p));
    network_t n;
    assert(parse_network("01234567890123456789012345678901\nabcdefgh",41,&n));
    profiles_promote(&p,&n);
    assert(profiles_valid(&p) && p.count==1);
    assert(profile_next(0,1,true)==-1 && profile_next(0,1,false)==0);
    for(int i=1;i<6;i++){
        n.ssid[31]='1'+i;
        profiles_promote(&p,&n);
        assert(profiles_valid(&p) && p.count==i+1);
        assert(profile_next(i-1,p.count,true)==i);
    }
    n=p.entry[3];n.password[0]='V';
    profiles_promote(&p,&n);
    assert(profiles_valid(&p) && p.count==6 && p.entry[0].password[0]=='V');
    assert(p.entry[1].ssid[31]=='6' && p.entry[5].ssid[31]=='1');
    n.ssid[31]='7';profiles_promote(&p,&n);
    assert(profiles_valid(&p) && p.count==6 && p.entry[5].ssid[31]=='2');
    assert(profile_next(5,6,true)==-1 && profile_next(5,6,false)==0);
    p.entry[1]=p.entry[2];assert(!profiles_valid(&p));
    p.count=7;assert(!profiles_valid(&p));
}
