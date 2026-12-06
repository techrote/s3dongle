#pragma once
#define ESP_RETURN_ON_FALSE(a,b,tag,...) do { (void)(tag); if (!(a)) return (b); } while(0)
