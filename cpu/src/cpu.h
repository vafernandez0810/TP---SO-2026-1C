#include <commons/config.h>
#include "./utils/utils.h"
#include "conexion.h"

typedef struct{
    t_log * logger; 
    char *ipScheduler;
    char *puertoScheduler;
    t_config* config;
    char *ipKernelMemory;
    char *puertoKernelMemory;
    char *ipMemory;
    char *puertoMemory;
    char *logLevel;
}t_cpu;

t_cpu *  inicializarCpu(int argc, char* argv[]);