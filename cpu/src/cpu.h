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
    TOTAL_ENUM
}CodOp;



typedef struct {
    CodOp op;
    int val1;
    int val2;

}Intruction;


typedef struct {
    char *pid_kernel;
    int pc;
    uint8_t AX, BX ,CX ,DX;
    uint32_t EAX,EBX, ECX,EDX,SI,DI;
}Registros;

typedef struct {
    Registros reg;
    int ir
} CPU;

typedef struct{
    Registros reg;
    void* tabla_segmentos;
}Contexto;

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
    Contexto * contexto
}t_cpu;

typedef void (*instr_handler)(CPU*, Intruction*);

void op_noop(CPU*, Intruction*);
void op_set(CPU*, Intruction*);
void op_sum(CPU*, Intruction*);
void up_sub(CPU*, Intruction*);
void op_jnz(CPU*, Intruction*);
void op_copy_memory(CPU*, Intruction*);
void op_mov_in(CPU*, Intruction*);
void op_mov_out(CPU*, Intruction*);
void op_mutex_create(CPU*, Intruction*);
void op_mutex_lock(CPU*, Intruction*);
void op_mutex_unlock(CPU*, Intruction*);
void op_mem_alloc(CPU*, Intruction*);
void op_mem_free(CPU*, Intruction*);
void op_sleep(CPU*, Intruction*);
void op_stdout(CPU*, Intruction*);
void op_stdin(CPU*, Intruction*);
void op_init_proc(CPU*, Intruction*);
void op_exit(CPU*, Intruction*);



instr_handler tabla[TOTAL_ENUM] ={
    [NOOP] = op_noop,
    [SET] = op_set,
    [SUM] = op_sum,
    [SUB] = up_sub,
    [JNZ] = op_jnz ,

    [COPY_MEM]= op_copy_memory,
    [MOV_IN]= op_mov_in,
    [MOV_OUT]= op_mov_out,
    [MUTEX_CREATE]= op_mutex_create,
    [MUTEX_LOCK]= op_mutex_lock,
    [MUTEX_UNLOCK]= op_mutex_unlock,
    [MEM_ALLOC] = op_mem_alloc,
    [MEM_FREE]= op_mem_free,
    [SLEEP]= op_sleep,
    [STDOUT]= op_stdout,
    [STDIN] = op_stdin,
    [INIT_PROC]= op_init_proc,
    [EXIT]= op_exit,
};



t_cpu *  inicializarCpu(int argc, char* argv[]);
int crearConexion(char *ip, char* puerto,t_log* logger);
void comunicarse_con_conexion(t_cpu* cpu,int socket, char* modulo, op_code codOp);


void ejecutar(CPU, Intruction);
#endif

void CargarContexto