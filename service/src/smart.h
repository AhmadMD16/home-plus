#pragma once
#include "work.h"
#include "cJSON.h"
cJSON *smart_run(WorkTask *task,const char *path,const cJSON *input);
