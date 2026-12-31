#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {bool mounted,ready; uint64_t total,available;} Storage;
typedef struct {char name[16]; bool dir; uint32_t size;} FileItem;
typedef struct {char path[96]; FileItem items[32]; int count,focus; bool more,error;} Browser;
extern Storage disk;
void storage_mount(void);
void storage_refresh(void);
void browser_open(Browser *b);
void browser_enter(Browser *b);
bool browser_back(Browser *b);
