#include "cpu.h"
#include <pthread.h>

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



t_cpu* inicializarCpu(int argc, char* argv[])
{
    t_cpu* cpu = malloc(sizeof(t_cpu));

    cpu->config             = config_create(argv[1]);
    cpu->logLevel           = config_get_string_value(cpu->config, "LOG_LEVEL");
    cpu->ipScheduler        = config_get_string_value(cpu->config, "IP_SCHEDULER");
    cpu->puertoScheduler    = config_get_string_value(cpu->config, "PUERTO_SCHEDULER");
    cpu->ipKernelMemory     = config_get_string_value(cpu->config, "IP_KERNEL_MEMORY");
    cpu->puertoKernelMemory = config_get_string_value(cpu->config, "PUERTO_KERNEL_MEMORY");
    cpu->ipMemory           = config_get_string_value(cpu->config, "IP_MEMORY");
    cpu->puertoMemory       = config_get_string_value(cpu->config, "PUERTO_MEMORY");

    char buffer[50] = "Cpu_";
    strcat(buffer, argv[2]);
    strcat(buffer, "_log.log");
    cpu->logger = log_create(buffer, "[CPU]", 1, logLevelFromString(cpu->logLevel));
    log_debug(cpu->logger, "CPU INICIANDO...");

    return cpu;
}

int crearConexion(char* ip, char* puerto, t_log* logger)
{
    int socket = crear_conexion(ip, puerto);

    if (socket == -1) {
        int count = 0;
        while (count <= 3 && socket == -1) {
            log_debug(logger, "Reintentando conexión... intento %d", count + 1);
            sleep(2);
            socket = crear_conexion(ip, puerto);
            count++;
        }
    }

    return socket;
}

// ─────────────────────────────────────────────────────────────
// Hilo 1 — Kernel Scheduler
// Handshake: CPU_KS_HANDSHAKE
// Recibe:    CPU_REQUEST (cuando el Scheduler le manda trabajo)
// Termina:   PEDIDO_DESCONEXION
// ─────────────────────────────────────────────────────────────
void* hilo_escuchar_scheduler(void* arg)
{
    t_hilo_conexion_args* args  = (t_hilo_conexion_args*) arg;
    t_cpu*                cpu    = args->cpu;
    int                   socket = args->socket;

    // 1. Handshake inicial
    t_paquete* hs = crear_paquete(CPU_KS_HANDSHAKE);
    enviar_paquete(hs, socket);
    eliminar_paquete(hs);
    log_info(cpu->logger, "Handshake enviado al Kernel Scheduler");

    // 2. Loop de escucha — acá el Scheduler manda trabajo
    while (1) {
        log_info(cpu->logger, "[KS] Esperando instruccion...");

        t_list* paquete = recibir_paquete(socket);

        if (paquete == NULL) {
            log_error(cpu->logger, "Se perdió la conexión con Kernel Scheduler");
            break;
        }

        int codOp = *(int*) list_get(paquete, 0);

        switch (codOp)
        {
            case CPU_REQUEST:
            {
                // El Scheduler nos manda un proceso a ejecutar.
                // Por ahora solo logueamos — acá va el fetch-decode-execute.
                // Los datos del proceso vendrían en lista[1], lista[2], etc.
                log_info(cpu->logger, "[KS] Recibí un proceso a ejecutar");

                // TODO: ejecutar el proceso
                // Cuando terminés, avisás al Scheduler el resultado:
                // t_paquete* resultado = crear_paquete(CPU_REQUEST);
                // agregar_a_paquete(resultado, &pid, sizeof(int));
                // enviar_paquete(resultado, socket);
                // eliminar_paquete(resultado);

                list_destroy_and_destroy_elements(paquete, free);
                break;
            }

            case PEDIDO_DESCONEXION:
            {
                log_info(cpu->logger, "[KS] Kernel Scheduler pidió desconexión");
                list_destroy_and_destroy_elements(paquete, free);
                free(args);
                liberar_conexion(socket);
                return NULL;   // termina el hilo → pthread_join en main desbloquea
            }

            default:
                log_info(cpu->logger, "[KS] op_code %d desconocido", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                break;
        }
    }

    free(args);
    liberar_conexion(socket);
    return NULL;
}

// ─────────────────────────────────────────────────────────────
// Hilo 2 — Kernel Memory
// Handshake: CPU_KM_HANDSHAKE
// Recibe:    CPU_KM_REQUEST (respuestas de memoria)
// Termina:   PEDIDO_DESCONEXION
// ─────────────────────────────────────────────────────────────
void* hilo_escuchar_kernel_memory(void* arg)
{
    t_hilo_conexion_args* args  = (t_hilo_conexion_args*) arg;
    t_cpu*                cpu    = args->cpu;
    int                   socket = args->socket;

    t_paquete* hs = crear_paquete(CPU_KM_HANDSHAKE);
    enviar_paquete(hs, socket);
    eliminar_paquete(hs);
    log_info(cpu->logger, "Handshake enviado al Kernel Memory");

    while (1) {
        log_info(cpu->logger, "[KM] Esperando respuesta...");

        t_list* paquete = recibir_paquete(socket);

        if (paquete == NULL) {
            log_error(cpu->logger, "Se perdió la conexión con Kernel Memory");
            break;
        }

        int codOp = *(int*) list_get(paquete, 0);

        switch (codOp)
        {
            case CPU_KM_REQUEST:
            {
                // Kernel Memory nos responde una operación de memoria
                log_info(cpu->logger, "[KM] Respuesta de Kernel Memory recibida");
                // TODO: procesar la respuesta
                list_destroy_and_destroy_elements(paquete, free);
                break;
            }

            case PEDIDO_DESCONEXION:
            {
                log_info(cpu->logger, "[KM] Kernel Memory pidió desconexión");
                list_destroy_and_destroy_elements(paquete, free);
                free(args);
                liberar_conexion(socket);
                return NULL;
            }

            default:
                log_info(cpu->logger, "[KM] op_code %d desconocido", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                break;
        }
    }

    free(args);
    liberar_conexion(socket);
    return NULL;
}

// ─────────────────────────────────────────────────────────────
// Hilo 3 — Memory (Memory Stick)
// Handshake: CPU_MS_HANDSHAKE
// Recibe:    MS_REQUEST (respuestas del memory stick)
// Termina:   PEDIDO_DESCONEXION
// ─────────────────────────────────────────────────────────────
void* hilo_escuchar_memory(void* arg)
{
    t_hilo_conexion_args* args  = (t_hilo_conexion_args*) arg;
    t_cpu*                cpu    = args->cpu;
    int                   socket = args->socket;

    t_paquete* hs = crear_paquete(CPU_MS_HANDSHAKE);
    enviar_paquete(hs, socket);
    eliminar_paquete(hs);
    log_info(cpu->logger, "Handshake enviado a Memory");

    while (1) {
        log_info(cpu->logger, "[MS] Esperando respuesta...");

        t_list* paquete = recibir_paquete(socket);

        if (paquete == NULL) {
            log_error(cpu->logger, "Se perdió la conexión con Memory");
            break;
        }

        int codOp = *(int*) list_get(paquete, 0);

        switch (codOp)
        {
            case MS_REQUEST:
            {
                log_info(cpu->logger, "[MS] Respuesta de Memory recibida");
                // TODO: procesar la respuesta
                list_destroy_and_destroy_elements(paquete, free);
                break;
            }

            case PEDIDO_DESCONEXION:
            {
                log_info(cpu->logger, "[MS] Memory pidió desconexión");
                list_destroy_and_destroy_elements(paquete, free);
                free(args);
                liberar_conexion(socket);
                return NULL;
            }

            default:
                log_info(cpu->logger, "[MS] op_code %d desconocido", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                break;
        }
    }

    free(args);
    liberar_conexion(socket);
    return NULL;
}

void decode_execute(t_cpu* cpu , Intruction *inst){
    instr_handler funcion = tabla[inst->op];
    if(funcion != NULL){
        funcion(cpu, inst);
    }
}


void *hiloAtenderInstruccion(void* arg){
    t_cpu *cpu = (t_cpu*) arg;
    while(1){

        Intruction inst = fetch(cpu);
        decode_execute(cpu ,&inst);
    }

    return NULL;
}




Intruction fetch(t_cpu* cpu){
    t_paquete *paquete  = crear_paquete(PC_CPU);
    agregar_a_paquete(paquete, cpu->contexto->reg->pc, sizeof(int)); // el PC esta en veremos de como lo mando 
    enviar_paquete(paquete, cpu->socket_kernel_memory);

    t_list *respuesta = recibir_paquete(cpu->socket_kernel_memory);
    
    Intruction instr;

    instr.op = *(int*)list_get(respuesta,0);
    instr.val1 = (int* )list_get(respuesta,1);
    instr.val2 =(int* )list_get(respuesta,2);
    
    list_destroy_and_destroy_elements(respuesta, free);
    return instr;
}