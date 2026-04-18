#include <commons/config.h>
#include "conexion.h"
#include "utils.h"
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