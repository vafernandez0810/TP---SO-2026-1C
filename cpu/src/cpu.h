#ifndef CPU_H_
#define CPU_H_

#include <unistd.h> 
#include "utils.h"  
#include "contexto.h"
#include <semaphore.h>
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


// typedef struct {
//     char *pid_kernel;
//     int pc;
//     uint8_t AX, BX ,CX ,DX;
//     uint32_t EAX,EBX, ECX,EDX,SI,DI;
// }Registros;


// typedef struct{
//     Registros *reg;
//     void* tabla_segmentos;
// }Contexto;

typedef struct{
    // ---------------- LOG & CONFIG ----------------
    t_log *logger;
    t_config *config;

    char *logLevel;
    char idCpu;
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
    int *pid_proceso;

    // ---------------- CONTEXTO ----------------
    t_contexto *intruccion;

    // ---------------- CONTROL CPU ----------------
    int ejecutando;      // 1 = ejecutando, 0 = detenido
    int desalojado;      // flag para corte de ejecución

    // ---------------- INTERRUPCIONES ----------------
    int interrupcion;            // flag (0/1)
    char *pid_interrumpido;      // PID al que aplica la interrupción
    int motivo_interrupcion;     // opcional (quantum, kill, etc.)

    // ---------------- SINCRONIZACIÓN ----------------
    pthread_mutex_t mutex_interrupcion;
    sem_t sem_pid_listo;
    sem_t sem_contexto_listo;
}t_cpu;

void verificar_cpu(t_cpu* cpu);

// ── NUEVO ──────────────────────────────────────────
typedef struct {
    t_cpu* cpu;
    int    socket;
    char*  modulo;   // "Kernel Scheduler", "Kernel Memory", etc.
} t_hilo_conexion_args;
// ───────────────────────────────────────────────────

t_cpu* inicializarCpu(int argc, char* argv[]);
int    crearConexion(char* ip, char* puerto, t_log* logger, char * modulo, op_code InstOperacion);

// Reemplaza comunicarse_con_conexion — ahora cada módulo
// tiene su propio hilo de escucha
void* hilo_escuchar_scheduler   (void* arg);
void* hilo_escuchar_kernel_memory(void* arg);
void* hilo_escuchar_memory      (void* arg);
void* hilo_conectar_scheduler(void* arg);
void* hilo_conectar_Kernel_memory(void* arg);
void* hilo_conectar_memory(void* arg);
typedef struct {
    InstOperacion op;
    char* val1;
    char* val2;

}Intruction;

void iniciarlizarConexionScheduler(t_cpu *cpu);
void iniciarlizarConexionesKernelMemory(t_cpu *cpu);
void iniciarlizarConexionesMemory(t_cpu *cpu);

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


void comunicarse_con_conexion(t_cpu* cpu,int socket,t_paquete *paquete , char* modulo);


void *hiloAtenderInstruccion(void* arg);
void *hiloAtenderInterrupcion(void* arg);

void decode_execute(t_cpu* cpu , Intruction *inst);
#endif