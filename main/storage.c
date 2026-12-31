#include "storage.h"
#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "esp_log.h"
#include "esp_system.h"
#include "sdmmc_cmd.h"
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#define ROOT "/sdcard/LEOOS"
Storage disk;

void storage_refresh(void){
    if(!disk.mounted)return;
    if(esp_vfs_fat_info("/sdcard",&disk.total,&disk.available)!=ESP_OK){
        disk.total=disk.available=0;
        ESP_LOGW("storage","FAT info unavailable");
    }
}
static bool prepare_dirs(void){
    const char *dirs[]={ROOT,ROOT "/APPS",ROOT "/ASSETS",ROOT "/CACHE",ROOT "/CONFIG",ROOT "/LOGS"};
    for(size_t i=0;i<sizeof dirs/sizeof *dirs;i++){
        if(mkdir(dirs[i],0755)==0)continue;
        struct stat st;
        if(errno!=EEXIST || stat(dirs[i],&st) || !S_ISDIR(st.st_mode))return false;
    }
    return true;
}
// Bounded boot records. Never replace, append to or delete an existing file.
static void log_boot(void){
    if(disk.available<1024*1024)return;
    for(int i=0;i<16;i++){
        char name[64],line[128];
        snprintf(name,sizeof name,ROOT "/LOGS/BOOT%02d.TXT",i);
        int fd=open(name,O_WRONLY|O_CREAT|O_EXCL,0600);
        if(fd<0){if(errno==EEXIST)continue;return;}
        int len=snprintf(line,sizeof line,"LeoOS 0.4.0 / %s / reset %d / SD free %llu bytes\n",
                         esp_get_idf_version(),(int)esp_reset_reason(),(unsigned long long)disk.available);
        bool ok=write(fd,line,len)==len && fsync(fd)==0;
        if(close(fd)!=0)ok=false;
        ESP_LOGI("storage","boot record %02d %s",i,ok?"saved":"failed");
        return;
    }
}
void storage_mount(void){
    sdmmc_host_t host=SDSPI_HOST_DEFAULT();
    host.slot=SPI2_HOST;
    host.max_freq_khz=10000;
    sdspi_device_config_t cfg=SDSPI_DEVICE_CONFIG_DEFAULT();
    cfg.host_id=SPI2_HOST;
    cfg.gpio_cs=GPIO_NUM_2;
    esp_vfs_fat_mount_config_t options={.format_if_mount_failed=false,.max_files=3};
    sdmmc_card_t *card=NULL;
    esp_err_t err=esp_vfs_fat_sdspi_mount("/sdcard",&host,&cfg,&options,&card);
    if(err!=ESP_OK){
        gpio_reset_pin(GPIO_NUM_2);
        gpio_set_level(GPIO_NUM_2,1);
        gpio_set_direction(GPIO_NUM_2,GPIO_MODE_OUTPUT);
        ESP_LOGW("storage","SD unavailable: %s, continuing without format",esp_err_to_name(err));
        return;
    }
    disk.mounted=true;
    disk.ready=prepare_dirs();
    storage_refresh();
    if(disk.ready){log_boot();storage_refresh();}
    ESP_LOGI("storage","/sdcard SDSPI CS=2 LeoOS dirs=%d total=%llu free=%llu",disk.ready,disk.total,disk.available);
}
static void read_dir(Browser *b){
    b->count=b->focus=0;b->more=false;b->error=false;
    DIR *dir=opendir(b->path);
    if(!dir){b->error=true;return;}
    struct dirent *e;
    while((e=readdir(dir))){
        if(e->d_name[0]=='.' || strchr(e->d_name,'/') || strchr(e->d_name,'\\') ||
           strchr(e->d_name,':') || strlen(e->d_name)>=sizeof b->items[0].name)continue;
        if(b->count>=32){b->more=true;break;}
        FileItem *item=b->items+b->count++;
        strlcpy(item->name,e->d_name,sizeof item->name);
        char path[128];struct stat st;
        snprintf(path,sizeof path,"%s/%s",b->path,item->name);
        if(stat(path,&st)){b->count--;continue;}
        item->dir=S_ISDIR(st.st_mode);
        item->size=st.st_size;
    }
    closedir(dir);
}
void browser_open(Browser *b){
    strlcpy(b->path,ROOT,sizeof b->path);
    read_dir(b);
}
void browser_enter(Browser *b){
    if(!b->count)return;
    FileItem *item=&b->items[b->focus];
    if(!item->dir || strlen(b->path)+strlen(item->name)+2>sizeof b->path)return;
    strcat(b->path,"/");strcat(b->path,item->name);
    read_dir(b);
}
bool browser_back(Browser *b){
    if(strlen(b->path)<=strlen(ROOT))return false;
    *strrchr(b->path,'/')=0;read_dir(b);return true;
}
