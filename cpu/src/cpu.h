#ifndef CPU_H_
#define CPU_H_

#include <unistd.h> 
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
int crearConexion(char *ip, char* puerto,t_log* logger);
void comunicarse_con_conexion(t_cpu* cpu,int socket, char* modulo, op_code codOp);

#endif