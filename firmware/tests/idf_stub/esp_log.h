#pragma once
// Deliberately tiny logging sink for the exact detached native entry point.
void stub_log(const char*,const char*,const char*);
#define ESP_LOGI(tag,format,arg) stub_log(tag,format,arg)
