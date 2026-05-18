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
}InstOperacion;

typedef struct {
    t_log*   logger; 
    char*    ipScheduler;
    char*    puertoScheduler;
    t_config* config;
    char*    ipKernelMemory;
    char*    puertoKernelMemory;
    char*    ipMemory;
    char*    puertoMemory;
    char*    logLevel;
} t_cpu;

// ── NUEVO ──────────────────────────────────────────
typedef struct {
    t_cpu* cpu;
    int    socket;
    char*  modulo;   // "Kernel Scheduler", "Kernel Memory", etc.
} t_hilo_conexion_args;
// ───────────────────────────────────────────────────

t_cpu* inicializarCpu(int argc, char* argv[]);
int    crearConexion(char* ip, char* puerto, t_log* logger);

// Reemplaza comunicarse_con_conexion — ahora cada módulo
// tiene su propio hilo de escucha
void* hilo_escuchar_scheduler   (void* arg);
void* hilo_escuchar_kernel_memory(void* arg);
void* hilo_escuchar_memory      (void* arg);

typedef struct {
    InstOperacion op;
    char* val1;
    char* val2;

}Intruction;


typedef struct {
    char *pid_kernel;
    int pc;
    uint8_t AX, BX ,CX ,DX;
    uint32_t EAX,EBX, ECX,EDX,SI,DI;
}Registros;


typedef struct{
    Registros *reg;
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



typedef void (*instr_handler)(t_cpu*, Intruction*);

void op_noop(t_cpu*, Intruction*);
void op_set(t_cpu*, Intruction*);
void op_sum(t_cpu*, Intruction*);
void up_sub(t_cpu*, Intruction*);
void op_jnz(t_cpu*, Intruction*);
void op_copy_memory(t_cpu*, Intruction*);
void op_mov_in(t_cpu*, Intruction*);
void op_mov_out(t_cpu*, Intruction*);
void op_mutex_create(t_cpu*, Intruction*);
void op_mutex_lock(t_cpu*, Intruction*);
void op_mutex_unlock(t_cpu*, Intruction*);
void op_mem_alloc(t_cpu*, Intruction*);
void op_mem_free(t_cpu*, Intruction*);
void op_sleep(t_cpu*, Intruction*);
void op_stdout(t_cpu*, Intruction*);
void op_stdin(t_cpu*, Intruction*);
void op_init_proc(t_cpu*, Intruction*);
void op_exit(t_cpu*, Intruction*);

extern instr_handler tabla[TOTAL_ENUM];

Intruction fetch(t_cpu* cpu);


t_cpu *  inicializarCpu(int argc, char* argv[]);
int crearConexion(char *ip, char* puerto,t_log* logger);
void comunicarse_con_conexion(t_cpu* cpu,int socket, char* modulo, op_code InstOperacion);


void *hiloAtenderInstruccion(void* arg);

void decode_execute(t_cpu* cpu , Intruction *inst);
#endif