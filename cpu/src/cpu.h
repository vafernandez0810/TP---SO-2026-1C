#ifndef CPU_H_
#define CPU_H_

#include <unistd.h> 
#include "utils.h"  

typedef enum{
    NOOP,
    SET ,
    SUM ,
    SUB ,
    JNZ ,
    COPY_MEM,
    MOV_IN,
    MOV_OUT,
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC ,
    MEM_FREE,
    SLEEP,
    STDOUT,
    STDIN ,
    INIT_PROC,
    EXIT,
}CodOp;


typedef struct {
    CodOp op;
    int val1;
    int val2;

}Intruccion;



typedef struct {
    int pc;
    uint8_t AX, BX ,CX ,DX;
    int EAX,EBX, ECX,EDX,SI,DI;
    int ir;
} CPU;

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
    char *pid_kernel;
}t_cpu;

t_cpu *  inicializarCpu(int argc, char* argv[]);
int crearConexion(char *ip, char* puerto,t_log* logger);
void comunicarse_con_conexion(t_cpu* cpu,int socket, char* modulo, op_code codOp);


void ejecutar(t_cpu);
#endif