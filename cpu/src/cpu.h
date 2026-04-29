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
    int ir;
} CPU;

typedef struct{
    Registros reg;
    void* tabla_segmentos;
}Contexto;

typedef struct{
    // ---------------- LOG & CONFIG ----------------
    t_log *logger;
    t_config *config;

    char *logLevel;

    // ---------------- CONEXIONES ----------------
    char *ipScheduler;
    char *puertoScheduler;

    char *ipKernelMemory;
    char *puertoKernelMemory;

    char *ipMemory;
    char *puertoMemory;

    // ---------------- SOCKETS ----------------
    int socket_scheduler;
    int socket_memory;
    int socket_kernel_memory;
    int socket_interrupt;

    // ---------------- PROCESO EN EJECUCIÓN ----------------
    char *pid_kernel;

    // ---------------- CONTEXTO ----------------
    Contexto *contexto;

    // ---------------- CONTROL CPU ----------------
    int ejecutando;      // 1 = ejecutando, 0 = detenido
    int desalojado;      // flag para corte de ejecución

    // ---------------- INTERRUPCIONES ----------------
    int interrupcion;            // flag (0/1)
    char *pid_interrumpido;      // PID al que aplica la interrupción
    int motivo_interrupcion;     // opcional (quantum, kill, etc.)

    // ---------------- SINCRONIZACIÓN ----------------
    pthread_mutex_t mutex_interrupcion;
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

extern instr_handler tabla[TOTAL_ENUM];



t_cpu *  inicializarCpu(int argc, char* argv[]);
int crearConexion(char *ip, char* puerto,t_log* logger);
void comunicarse_con_conexion(t_cpu* cpu,int socket, char* modulo, op_code codOp);


void *hiloAtenderInstruccion(void* arg);
#endif

// void CargarContexto