// LCD task only. Never put the control PIN or other credentials in the URL.
#include "src/extra/libs/qrcode/qrcodegen.h"
static bool companion_boot=true,show_pin;
static void companion_draw(void){
    static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(2)];
    static char encoded[32];
    const char *url=control_address();
    if(strcmp(encoded,url)){
        uint8_t tmp[sizeof qr];
        qr[0]=0;
        if(qrcodegen_encodeText(url,tmp,qr,qrcodegen_Ecc_MEDIUM,2,2,qrcodegen_Mask_AUTO,true)){
            strlcpy(encoded,url,sizeof encoded);
            ESP_LOGI("control","Companion QR ready, modules=%d",qrcodegen_getSize(qr));
        }else encoded[0]=0;
    }
    fb_fill(C_BG);
    centered(PORTRAIT?22:8,"LeoOS  /  Companion",C_ACC);
    if(qr[0]){
        int scale=PORTRAIT?5:4,n=qrcodegen_getSize(qr),side=(n+8)*scale;
        int x=(WIDTH-side)/2,y=PORTRAIT?50:32;
        fb_rect(x,y,side,side,0xffff);
        for(int j=0;j<n;j++)for(int i=0;i<n;i++)
            if(qrcodegen_getModule(qr,i,j))fb_rect(x+(i+4)*scale,y+(j+4)*scale,scale,scale,0);
    }
    centered(HEIGHT-70,url,C_TEXT);
    if(show_pin)draw_text((WIDTH-text_width(control_pin(),2))/2,HEIGHT-49,control_pin(),C_ACC,2);
    else centered(HEIGHT-44,"PIN  /  HOLD BOOT",C_ACC);
    if(!show_pin)centered(HEIGHT-23,"KEY3  /  BACK",C_DIM);
}
