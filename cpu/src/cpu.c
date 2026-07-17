#include "cpu.h"
#include <string.h>
#include <stdlib.h>

#ifndef T_MS_INFO
#define T_MS_INFO
typedef struct {
    int socket;
    uint32_t offset;
    uint32_t tamanio;
} t_ms_info;
#endif

instr_handler tabla[TOTAL_ENUM] = {
    [NOOP]         = op_noop,
    [SET]          = op_set,
    [SUM]          = op_sum,
    [SUB]          = op_sub,
    [JNZ]          = op_jnz,
    [COPY_MEM]     = op_copy_memory,
    [MOV_IN]       = op_mov_in,
    [MOV_OUT]      = op_mov_out,
    [MUTEX_CREATE] = op_mutex_create,
    [MUTEX_LOCK]   = op_mutex_lock,
    [MUTEX_UNLOCK] = op_mutex_unlock,
    [MEM_ALLOC]    = op_mem_alloc,
    [MEM_FREE]     = op_mem_free,
    [SLEEP]        = op_sleep,
    [STDOUT]       = op_stdout,
    [STDIN]        = op_stdin,
    [INIT_PROC]    = op_init_proc,
    [EXIT]         = op_exit,
};

char* nombres[] = {
    "NOOP", "SET", "SUM", "SUB", "JNZ",
    "COPY_MEM","MOV_IN" ,"MOV_OUT", "MUTEX_CREATE", "MUTEX_LOCK",
    "MUTEX_UNLOCK", "MEM_ALLOC", "MEM_FREE", "SLEEP",
    "STDOUT", "STDIN","INIT_PROC", "EXIT","TOTAL_ENUM", 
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
    cpu->idCpu              = atoi(argv[2]);

    cpu->contexto              = NULL;
    cpu->tabla_segmentos       = NULL;
    cpu->memory_sticks         = list_create(); 
    cpu->pid_proceso           = -1;
    cpu->ejecutando            = false;

    cpu->hay_proceso           = false;
    cpu->interrupcion_pendiente = false;
    cpu->pid_interrumpido      = -1;
    cpu->motivo_interrupcion   = -1;

    pthread_mutex_init(&cpu->mutex_proceso,      NULL);
    pthread_cond_init (&cpu->cond_proceso,       NULL);
    pthread_mutex_init(&cpu->mutex_interrupcion, NULL);

    char buffer[64];
    snprintf(buffer, sizeof(buffer), "Cpu_%s_log.log", argv[2]);
    cpu->logger = log_create(buffer, "[CPU]", 1, logLevelFromString(cpu->logLevel));
    // log_debug(cpu->logger, "CPU %d INICIANDO...", cpu->idCpu);

    return cpu;
}

int iniciarlizarConexion(char * ip, char *puerto, char* modulo, op_code codOP, t_cpu *cpu){
    int socket = crear_conexion(ip,puerto);
    if (socket == -1) {
        // log_error(cpu->logger, "No pude conectarme al %s",modulo);
        return EXIT_FAILURE;
    }
    t_paquete* paquete = crear_paquete(codOP);
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
    // log_info(cpu->logger, "Handshake enviado al %s", modulo);
    
    t_paquete* paqueteID = crear_paquete(CPU_ID);
    agregar_a_paquete(paqueteID,&(cpu->idCpu), sizeof(int));
    enviar_paquete(paqueteID, socket);
    eliminar_paquete(paqueteID);
    return socket;
}

void verificar_cpu(t_cpu* cpu)
{
    // log_info(cpu->logger, "CPU %d lista", cpu->idCpu);
    // log_info(cpu->logger, "Scheduler:    %s:%s", cpu->ipScheduler, cpu->puertoScheduler);
    // log_info(cpu->logger, "KernelMemory: %s:%s", cpu->ipKernelMemory, cpu->puertoKernelMemory);
}

t_list* recibir_paquete_de_km(t_cpu* cpu) {
    while (1) {
        t_list* paquete = recibir_paquete(cpu->socket_kernel_memory);
        if (!paquete) return NULL;

        int codOp = *(int*)list_get(paquete, 0);

        if (codOp == KM_TMS) {
            cpu->tam_max_segmento = *(int*)list_get(paquete, 1);
            list_destroy_and_destroy_elements(paquete, free);
            continue;
        }

        if (codOp == MS_CONECTADO) {
            char* ip = list_get(paquete, 1);
            char* puerto = list_get(paquete, 2);
            uint32_t tamanio = *(uint32_t*)list_get(paquete, 3);
            uint32_t offset = *(uint32_t*)list_get(paquete, 4);

            int socket_ms = crear_conexion(ip, puerto);
            if (socket_ms != -1) {
                t_paquete* handshake = crear_paquete(CPU_MS_HANDSHAKE);
                enviar_paquete(handshake, socket_ms);
                eliminar_paquete(handshake);

                t_ms_info* ms = malloc(sizeof(t_ms_info));
                ms->socket = socket_ms;
                ms->offset = offset;
                ms->tamanio = tamanio;
                list_add(cpu->memory_sticks, ms);

                t_paquete* paquete_id = crear_paquete(CPU_ID);
                agregar_a_paquete(paquete_id, &cpu->idCpu, sizeof(int));
                enviar_paquete(paquete_id, socket_ms);
                eliminar_paquete(paquete_id);

                log_info(cpu->logger, "Conectado a Memory Stick dinámico - offset global: %u", offset);
            }
            list_destroy_and_destroy_elements(paquete, free);
            continue;
        }

        return paquete;
    }
}

void* hilo_scheduler(void* arg)
{
    t_cpu* cpu = (t_cpu*) arg;

    while (1) {
        t_list* paquete = recibir_paquete(cpu->socket_scheduler);

        if (paquete == NULL) {
            // log_error(cpu->logger, "[HILO1] Perdí conexión con el Scheduler");
            break;
        }

        int codOp = *(int*) list_get(paquete, 0);

        switch (codOp) {
            case EXEC_PROCESS: {
                int pid = *(int*) list_get(paquete, 1);
                list_destroy_and_destroy_elements(paquete, free);

                pthread_mutex_lock(&cpu->mutex_proceso);
                cpu->pid_proceso = pid;
                cpu->hay_proceso = true;
                pthread_cond_signal(&cpu->cond_proceso);
                pthread_mutex_unlock(&cpu->mutex_proceso);

                // log_info(cpu->logger, "[HILO1] Nuevo proceso PID=%d", pid);
                break;
            }

            case INTERRUPCION: {
                int pid = *(int*) list_get(paquete, 1);
                list_destroy_and_destroy_elements(paquete, free);

                pthread_mutex_lock(&cpu->mutex_interrupcion);
                cpu->interrupcion_pendiente = true;
                cpu->pid_interrumpido       = pid;
                pthread_mutex_unlock(&cpu->mutex_interrupcion);

                // log_info(cpu->logger, "[HILO1] Interrupción PID=%d ", pid);
                break;
            }

            case PEDIDO_DESCONEXION:
                // log_info(cpu->logger, "[HILO1] Scheduler pidió desconexión");
                list_destroy_and_destroy_elements(paquete, free);
                return NULL;

            default:
                // log_info(cpu->logger, "[HILO1] op_code %d desconocido", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                break;
        }
    }

    return NULL;
}

void* hilo_ciclo_cpu(void* arg)
{
    t_cpu* cpu = (t_cpu*) arg;

    while (1) {
        pthread_mutex_lock(&cpu->mutex_proceso);
        while (!cpu->hay_proceso)
            pthread_cond_wait(&cpu->cond_proceso, &cpu->mutex_proceso);
        cpu->hay_proceso = false;
        int pid_actual = cpu->pid_proceso; 
        pthread_mutex_unlock(&cpu->mutex_proceso);

        if(pid_actual < 0) continue;

        // log_info(cpu->logger, "[HILO2] Ejecutando PID=%d", pid_actual);

        t_paquete* req = crear_paquete(KM_GET_CONTEXTO);
        agregar_a_paquete(req, &pid_actual, sizeof(int));
        enviar_paquete(req, cpu->socket_kernel_memory);
        eliminar_paquete(req);

        t_list* resp = recibir_paquete_de_km(cpu);
        if (resp == NULL) {
            // log_error(cpu->logger, "[HILO2] Error pidiendo contexto");
            break;
        }

        int cod = *(int*) list_get(resp, 0);
        if (cod != KM_RESPONSE_CONTEXTO) {
            // log_error(cpu->logger, "[HILO2] Respuesta inesperada de KM: %d", cod);
            list_destroy_and_destroy_elements(resp, free);
            break;
        }
        
        t_contexto_ejecucion* ctx_ejec = deserializar_contexto(list_get(resp, 1));
        list_destroy_and_destroy_elements(resp, free);

        if (cpu->contexto != NULL) free(cpu->contexto);
        cpu->contexto = ctx_ejec->contexto;

        if (cpu->tabla_segmentos != NULL)
            list_destroy_and_destroy_elements(cpu->tabla_segmentos, free);
        cpu->tabla_segmentos = list_create();

        for (int i = 0; i < ctx_ejec->cantidad_segmentos; i++) {
            t_segmento_serializable* seg = malloc(sizeof(t_segmento_serializable));
            *seg = ctx_ejec->segmentos[i];
            list_add(cpu->tabla_segmentos, seg);
        }

        free(ctx_ejec->segmentos);
        free(ctx_ejec);
        
        cpu->ejecutando = true;

        while (cpu->ejecutando) {
            Instruccion inst = fetch(cpu);
            if (inst.op == TOTAL_ENUM) {
                // log_error(cpu->logger, "[HILO2] Instrucción inválida");
                cpu->ejecutando = false;
                break;
            }

            decode_execute(cpu, &inst);

            if (inst.val1) free(inst.val1);
            if (inst.val2) free(inst.val2);

            if (!cpu->ejecutando) break;                          

            atender_interrupciones(cpu);
        }

        // log_info(cpu->logger, "[HILO2] PID=%d terminó ciclo", pid_actual);
        
        pthread_mutex_lock(&cpu->mutex_interrupcion);
        cpu->interrupcion_pendiente = false;
        cpu->pid_interrumpido = -1;
        pthread_mutex_unlock(&cpu->mutex_interrupcion);
        
        if (cpu->contexto != NULL) {
            free(cpu->contexto);
            cpu->contexto = NULL;
        }
    }

    return NULL;
}

void atender_interrupciones(t_cpu* cpu){
    pthread_mutex_lock(&cpu->mutex_interrupcion);
    bool hay_int = cpu->interrupcion_pendiente;
    int pid_interrupcion = cpu->pid_interrumpido;
    pthread_mutex_unlock(&cpu->mutex_interrupcion);

    if (hay_int && pid_interrupcion == cpu->pid_proceso) {
        // Log mínimo y obligatorio: Interrupción Recibida
        log_info(cpu->logger, "## Interrupción recibida");

        enviar_contexto_a_km(cpu);

        pthread_mutex_lock(&cpu->mutex_interrupcion);
        cpu->interrupcion_pendiente = false;
        cpu->pid_interrumpido       = -1;
        pthread_mutex_unlock(&cpu->mutex_interrupcion);

        cpu->ejecutando = false;
        notificar_desalojo(cpu, CPU_LIBRE);

    } else if(hay_int && pid_interrupcion != cpu->pid_proceso){
        pthread_mutex_lock(&cpu->mutex_interrupcion);
        cpu->interrupcion_pendiente = false;
        cpu->pid_interrumpido       = -1;
        pthread_mutex_unlock(&cpu->mutex_interrupcion);   
    }
}

Instruccion fetch(t_cpu* cpu)
{
    Instruccion inst = { .op = TOTAL_ENUM, .val1 = NULL, .val2 = NULL };

    t_paquete* p = crear_paquete(KM_FETCH_INSTRUCTION);
    agregar_a_paquete(p, &cpu->pid_proceso,  sizeof(int));
    agregar_a_paquete(p, &cpu->contexto->pc, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_kernel_memory);
    eliminar_paquete(p);

    t_list* resp = recibir_paquete_de_km(cpu);
    
    if (resp == NULL) {
        // log_error(cpu->logger, "[FETCH] Sin respuesta de KM");
        return inst;
    }

    int codOp = *(int*) list_get(resp, 0);

    if (codOp == KM_ERROR) {
        // log_error(cpu->logger, "## PID: %d FETCH Error: PC %d fuera de rango o proceso inexistente", cpu->pid_proceso, cpu->contexto->pc);
        list_destroy_and_destroy_elements(resp, free);
        return inst; // Retorna TOTAL_ENUM, lo que forzará al HILO2 a romper el ciclo y desalojar
    }
    
    // Log mínimo y obligatorio: Fetch Instrucción
    log_info(cpu->logger, "## PID: %d - FETCH - Program Counter: %d", cpu->pid_proceso, cpu->contexto->pc);
  
    if (codOp == KM_RESPONSE_INTRUCTION) {
        char* linea = (char*) list_get(resp, 1);
        char** tokens = string_split(linea, " ");

        inst.op = parsear_operacion(tokens[0]);

        if(string_array_size(tokens) > 1 ){
            inst.val1 = (tokens[1] != NULL) ? strdup(tokens[1]) : NULL;
            inst.val2 = (tokens[2] != NULL) ? strdup(tokens[2]) : NULL;
        } else {
            inst.val1 = NULL;
            inst.val2 = NULL;
        }
        for (int i = 0; tokens[i] != NULL; i++) free(tokens[i]);
        free(tokens);
    } else {
        // log_error(cpu->logger, "[FETCH] op_code inesperado: %d", codOp);
    }

    list_destroy_and_destroy_elements(resp, free);
    return inst;
}

void decode_execute(t_cpu* cpu, Instruccion* inst)
{
    instr_handler fn = tabla[inst->op];
    
    char parametros[64] = "";
    if (inst->val1 && inst->val2) snprintf(parametros, sizeof(parametros), "%s %s", inst->val1, inst->val2);
    else if (inst->val1) snprintf(parametros, sizeof(parametros), "%s", inst->val1);
    
    // Log mínimo y obligatorio: Instrucción Ejecutada
    log_info(cpu->logger, "## PID: %d - Ejecutando: %s - %s", cpu->pid_proceso, nombres[inst->op], parametros);
    
    if (fn != NULL) fn(cpu, inst);
    // else log_error(cpu->logger, "[EXECUTE] Handler no definido op=%d", inst->op);
}

void enviar_contexto_a_km(t_cpu* cpu)
{
    t_buffer* buf = serializar_contexto(cpu->contexto, cpu->tabla_segmentos);

    t_paquete* p = crear_paquete(KM_SET_CONTEXTO);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    agregar_a_paquete(p, buf->stream, buf->size);
    enviar_paquete(p, cpu->socket_kernel_memory);
    eliminar_paquete(p);
    liberar_buffer_contexto(buf);

    t_list* resp = recibir_paquete_de_km(cpu);
    if (resp != NULL) list_destroy_and_destroy_elements(resp, free);
}

void notificar_desalojo(t_cpu* cpu, op_code codOP)
{
    t_paquete* p = crear_paquete(codOP);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    // log_info(cpu->logger, "[CPU] PID=%d devuelto al Scheduler ",cpu->pid_proceso);
}

op_code parsear_operacion(char* str)
{
    if (strcmp(str, "NOOP") == 0) return NOOP;
    if (strcmp(str, "SET") == 0) return SET;
    if (strcmp(str, "SUM") == 0) return SUM;
    if (strcmp(str, "SUB") == 0) return SUB;
    if (strcmp(str, "JNZ") == 0) return JNZ;
    if (strcmp(str, "COPY_MEM") == 0) return COPY_MEM;
    if (strcmp(str, "MOV_IN") == 0) return MOV_IN;
    if (strcmp(str, "MOV_OUT") == 0) return MOV_OUT;
    if (strcmp(str, "MUTEX_CREATE") == 0) return MUTEX_CREATE;
    if (strcmp(str, "MUTEX_LOCK") == 0) return MUTEX_LOCK;
    if (strcmp(str, "MUTEX_UNLOCK") == 0) return MUTEX_UNLOCK;
    if (strcmp(str, "MEM_ALLOC") == 0) return MEM_ALLOC;
    if (strcmp(str, "MEM_FREE")== 0) return MEM_FREE;
    if (strcmp(str, "SLEEP") == 0) return SLEEP;
    if (strcmp(str, "STDOUT") == 0) return STDOUT;
    if (strcmp(str, "STDIN") == 0) return STDIN;
    if (strcmp(str, "INIT_PROC") == 0) return INIT_PROC;
    if (strcmp(str, "EXIT") == 0) return EXIT;
    return TOTAL_ENUM;
}