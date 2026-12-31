#include <assert.h>
#include <math.h>
#include <string.h>
#include "local_phrases.h"

int main(void){
    assert(!local_match(-1,1) && !local_match(0,1) && !local_match(LOCAL_COUNT+1,1));
    int cloud=0;
    for(int i=0;i<LOCAL_COUNT;i++){
        const LocalPhrase *p=&local_phrases[i];
        assert(strlen(p->pinyin)<63);
        for(int j=0;j<i;j++)assert(strcmp(p->pinyin,local_phrases[j].pinyin));
        assert(local_match(i+1,1.0f)==p);
        assert(!local_match(i+1,0.05f) && !local_match(i+1,NAN));
        assert(p->action>=0 && p->action<=LOCAL_CANCEL);
        if(p->action==LOCAL_CHAT){
            cloud++;assert(local_match(i+1,.149f)==p);
            assert(!local_match(i+1,.10f));
            assert(!strcmp(p->pinyin,"kai shi liao tian") || !strcmp(p->pinyin,"jin ru dui hua"));
        }
    }
    assert(cloud==2);
}
