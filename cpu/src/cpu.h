#ifndef CPU_H_
#define CPU_H_

#include <unistd.h>
#include <semaphore.h>
#include <stdbool.h>
#include <pthread.h>
#include "utils.h"
#include "contexto.h"

// typedef enum {
//     NOOP,
//     SET,
//     SUM,
//     SUB,
//     JNZ,
//     COPY_MEM,
//     MOV_IN,
//     MOV_OUT,
//     MUTEX_CREATE,
//     MUTEX_LOCK,
//     MUTEX_UNLOCK,
//     MEM_ALLOC,
//     MEM_FREE,
//     SLEEP,
//     STDOUT,
//     STDIN,
//     EXIT,
//     TOTAL_ENUM
// } InstOperacion;

typedef struct {
    op_code op;
    char* val1;
    char* val2;
} Instruccion;

typedef struct {
    int numSegmento;
    int numDesplazamiento;
    
} DireFisica;

typedef struct {
    // Config y log
    t_log*    logger;
    t_config* config;
    char*     logLevel;
    int    idCpu;

    // Conexiones como cliente
    char* ipScheduler;
    char* puertoScheduler;
    char* ipKernelMemory;
    char* puertoKernelMemory;
    char* ipMemory;
    char* puertoMemory;

    // Sockets
    int socket_scheduler;
    int socket_kernel_memory;
    int socket_memory;

    // memoria
    int tam_max_segemento;

     // Proceso en ejecución
    int         pid_proceso;
    t_contexto* contexto;
    bool        ejecutando;

    // Sincronización: nuevo proceso
    // Hilo 1 escribe pid_proceso y señaliza con cond_proceso
    // Hilo 2 espera en cond_proceso y arranca el ciclo
    pthread_mutex_t mutex_proceso;
    pthread_cond_t  cond_proceso;
    bool hay_proceso;    // variable de estado protegida por mutex_proceso
    t_list * tabla_segmentos;
    // Sincronización: interrupciones
    // Hilo 1 escribe los tres campos bajo mutex_interrupcion
    // Hilo 2 lee los tres campos bajo mutex_interrupcion
    pthread_mutex_t mutex_interrupcion;
    bool interrupcion_pendiente; // protegida por mutex_interrupcion
    int  pid_interrumpido;       // protegido por mutex_interrupcion
    int  motivo_interrupcion;    // protegido por mutex_interrupcion


} t_cpu;

typedef void (*instr_handler)(t_cpu*, Instruccion*);
extern instr_handler tabla[TOTAL_ENUM];

t_cpu*        inicializarCpu(int argc, char* argv[]);
void          verificar_cpu(t_cpu* cpu);
op_code parsear_operacion(char* str);

Instruccion fetch(t_cpu* cpu);
void decode_execute(t_cpu* cpu, Instruccion* inst);
void enviar_contexto_a_km(t_cpu* cpu);
void atender_interrupciones(t_cpu* cpu);
void notificar_desalojo(t_cpu* cpu, op_code codOP);
int iniciarlizarConexion(char * ip, char *puerto, char* modulo, op_code codOP, t_cpu *cpu);

uint8_t*  getRegistro(t_cpu* cpu, char* nombre);
uint32_t* getRegistroExtendido(t_cpu* cpu, char* nombre);

void* hilo_scheduler (void* arg);
void* hilo_ciclo_cpu (void* arg);
char * parsear_operacion_to_str(op_code* opCode);
uint32_t calcularDireccion(int direccionLogica,t_cpu * cpu );
uint32_t pedirValorAMemory(t_cpu *cpu, uint32_t direFisica, uint32_t tamanio);
uint32_t obtener_tamanio_registro(t_cpu* cpu, char* nombre);
op_code validarOperacion(op_code operacion );

uint32_t leerEnMemoria(t_cpu * cpu, int socket, op_code operacion, uint32_t direFisica, uint32_t tamanio );
void * escribirMemoria(t_cpu * cpu, int socket, op_code operacion, uint32_t direFisica, uint32_t tamanio, void *  valor );

void op_noop        (t_cpu*, Instruccion*);
void op_set         (t_cpu*, Instruccion*);
void op_sum         (t_cpu*, Instruccion*);
void op_sub         (t_cpu*, Instruccion*);
void op_jnz         (t_cpu*, Instruccion*);
void op_copy_memory (t_cpu*, Instruccion*);
void op_mov_in      (t_cpu*, Instruccion*);
void op_mov_out     (t_cpu*, Instruccion*);
void op_mutex_create(t_cpu*, Instruccion*);
void op_mutex_lock  (t_cpu*, Instruccion*);
void op_mutex_unlock(t_cpu*, Instruccion*);
void op_mem_alloc   (t_cpu*, Instruccion*);
void op_mem_free    (t_cpu*, Instruccion*);
void op_sleep       (t_cpu*, Instruccion*);
void op_stdout      (t_cpu*, Instruccion*);
void op_stdin       (t_cpu*, Instruccion*);
void op_init_proc   (t_cpu*, Instruccion*);
void op_exit        (t_cpu*, Instruccion*);

#endif