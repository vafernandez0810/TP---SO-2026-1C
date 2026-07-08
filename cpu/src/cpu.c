#include "cpu.h"
#include <string.h>
#include <stdlib.h>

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
    cpu->ipMemory           = config_get_string_value(cpu->config, "IP_MEMORY");
    cpu->puertoMemory       = config_get_string_value(cpu->config, "PUERTO_MEMORY");
    cpu->idCpu              = atoi(argv[2]);

    cpu->contexto              = NULL;
    cpu->pid_proceso           = -1;
    cpu->ejecutando            = false;
    cpu->tabla_segmentos       = NULL; 
    // Estado inicial: sin proceso, sin interrupción
    cpu->hay_proceso           = false;
    cpu->interrupcion_pendiente = false;
    cpu->pid_interrumpido      = -1;
    cpu->motivo_interrupcion   = -1;
    cpu->tam_max_segemento     = 256; // hardcodeo hasta que me lo mande kernel memory 
    // Mutex e inicialización de variable de condición
    // Ninguno arranca bloqueado — el estado se maneja con los bool
    pthread_mutex_init(&cpu->mutex_proceso,      NULL);
    pthread_cond_init (&cpu->cond_proceso,       NULL);
    pthread_mutex_init(&cpu->mutex_interrupcion, NULL);

    char buffer[64];
    snprintf(buffer, sizeof(buffer), "Cpu_%s_log.log", argv[2]);
    cpu->logger = log_create(buffer, "[CPU]", 1, logLevelFromString(cpu->logLevel));
    log_debug(cpu->logger, "CPU %d INICIANDO...", cpu->idCpu);

    return cpu;
}

int iniciarlizarConexion(char * ip, char *puerto, char* modulo, op_code codOP, t_cpu *cpu){
    int socket = crear_conexion(ip,puerto);
    if (socket == -1) {
        log_error(cpu->logger, "No pude conectarme al %s",modulo); return EXIT_FAILURE;
    }
    t_paquete* paquete = crear_paquete(codOP);
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
    log_info(cpu->logger, "Handshake enviado al %s", modulo);
    
    t_paquete* paqueteID = crear_paquete(CPU_ID);
    agregar_a_paquete(paqueteID,&(cpu->idCpu), sizeof(int));
    enviar_paquete(paqueteID, socket);
    eliminar_paquete(paqueteID);
    return socket;
}
void verificar_cpu(t_cpu* cpu)
{
    log_info(cpu->logger, "CPU %d lista", cpu->idCpu);
    log_info(cpu->logger, "Scheduler:    %s:%s", cpu->ipScheduler,
             cpu->puertoScheduler);
    log_info(cpu->logger, "KernelMemory: %s:%s", cpu->ipKernelMemory,
             cpu->puertoKernelMemory);
}

// ─────────────────────────────────────────────────────────────
// HILO 1 — SCHEDULER
// Escucha siempre. Recibe PID o interrupción.
// ─────────────────────────────────────────────────────────────
void* hilo_scheduler(void* arg)
{
    t_cpu* cpu = (t_cpu*) arg;

    while (1) {
        t_list* paquete = recibir_paquete(cpu->socket_scheduler);

        if (paquete == NULL) {
            log_error(cpu->logger, "[HILO1] Perdí conexión con el Scheduler");
            break;
        }

        int codOp = *(int*) list_get(paquete, 0);

        switch (codOp) {

            case EXEC_PROCESS: {
                int pid = *(int*) list_get(paquete, 1);
                list_destroy_and_destroy_elements(paquete, free);

                // Escribir PID y señalizar al Hilo 2
                // Todo bajo el mismo mutex para que Hilo 2
                // nunca vea hay_proceso=true con pid_proceso=-1
                pthread_mutex_lock(&cpu->mutex_proceso);
                cpu->pid_proceso = pid;
                cpu->hay_proceso = true;
                pthread_cond_signal(&cpu->cond_proceso);
                pthread_mutex_unlock(&cpu->mutex_proceso);

                log_info(cpu->logger, "[HILO1] Nuevo proceso PID=%d", pid);
                break;
            }

            case INTERRUPCION: {
                int pid    = *(int*) list_get(paquete, 1);
                // int motivo = *(int*) list_get(paquete, 2);// eliminar 
                list_destroy_and_destroy_elements(paquete, free);

                // Escribir los tres campos como unidad atómica
                // Si ya había una interrupción pendiente la sobreescribimos
                // (el Hilo 2 todavía no la procesó, pero la nueva tiene prioridad)
                pthread_mutex_lock(&cpu->mutex_interrupcion);
                cpu->interrupcion_pendiente = true;
                cpu->pid_interrumpido       = pid;
                // cpu->motivo_interrupcion    = motivo;
                pthread_mutex_unlock(&cpu->mutex_interrupcion);

                log_info(cpu->logger, "[HILO1] Interrupción PID=%d ",
                         pid);
                break;
            }

            case PEDIDO_DESCONEXION:
                log_info(cpu->logger, "[HILO1] Scheduler pidió desconexión");
                list_destroy_and_destroy_elements(paquete, free);
                return NULL;

            default:
                log_info(cpu->logger, "[HILO1] op_code %d desconocido", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                break;
        }
    }

    return NULL;
}

// ─────────────────────────────────────────────────────────────
// HILO 2 — CICLO CPU
// Se activa cuando mutex_proceso se libera.
// Antes de cada instrucción verifica mutex_interrupcion.
// ─────────────────────────────────────────────────────────────



void* hilo_ciclo_cpu(void* arg)
{
    t_cpu* cpu = (t_cpu*) arg;

    while (1) {

        // ── Esperar nuevo proceso ─────────────────────────────
        // pthread_cond_wait libera el mutex mientras espera
        // y lo retoma cuando cond_proceso es señalizada.
        // El while interno protege contra spurious wakeups
        // (despertares falsos que POSIX permite)
        pthread_mutex_lock(&cpu->mutex_proceso);
        while (!cpu->hay_proceso)
            pthread_cond_wait(&cpu->cond_proceso, &cpu->mutex_proceso);
        cpu->hay_proceso = false;
        int pid_actual = cpu->pid_proceso; // copia local para usar sin mutex
        pthread_mutex_unlock(&cpu->mutex_proceso);

        if(pid_actual < 0){
            continue;
        }

        log_info(cpu->logger, "[HILO2] Ejecutando PID=%d", pid_actual);

        // ── Pedir contexto a KernelMemory ─────────────────────
        t_paquete* req = crear_paquete(KM_GET_CONTEXTO);
        agregar_a_paquete(req, &pid_actual, sizeof(int));
        enviar_paquete(req, cpu->socket_kernel_memory);
        eliminar_paquete(req);

        t_list* resp = recibir_paquete(cpu->socket_kernel_memory);

        if (resp == NULL) {
            log_error(cpu->logger, "[HILO2] Error pidiendo contexto");
            break;
        }

        int cod = *(int*) list_get(resp, 0);
        if (cod != KM_RESPONSE_CONTEXTO) {
            log_error(cpu->logger, "[HILO2] Respuesta inesperada de KM: %d", cod);
            list_destroy_and_destroy_elements(resp, free);
            break;
        }



        // if (cpu->contexto != NULL) free(cpu->contexto); // testear esto 
        // cpu->contexto = deserializar_contexto(list_get(resp, 1));
        // list_destroy_and_destroy_elements(resp, free);
        
        t_contexto_ejecucion * ctx_desserializado = deserializar_contexto(list_get(resp, 1));
        list_destroy_and_destroy_elements(resp, free);

        if (cpu->contexto != NULL) free(cpu->contexto);
        cpu->contexto = ctx_desserializado->contexto;

        if(cpu->tabla_segmentos != NULL) list_destroy_and_destroy_elements(cpu->tabla_segmentos, free);
        cpu->tabla_segmentos = list_create();
        // log_info(cpu->logger, "cargando tabla de segmentos");
        log_debug(cpu->logger, "cantidad_segmentos = %d", ctx_desserializado->cantidad_segmentos);
        for(int i = 0; i < ctx_desserializado->cantidad_segmentos; i++){
            log_info(cpu->logger, "cargando tabla de segmentos");
            t_segmento_serializable *seg = malloc(sizeof(t_segmento_serializable));
            *seg = ctx_desserializado->segmentos[i];
            log_debug(cpu->logger, "id:%d, base: %d, limite: %d ",seg->id_segmento,seg->base,seg->limite );
            list_add(cpu->tabla_segmentos, seg);
        } 
        free(ctx_desserializado->segmentos);
        free(ctx_desserializado);


        log_info(cpu->logger, "[HILO2] Contexto cargado PC=%d", cpu->contexto->pc);

        // ── Ciclo de instrucción ──────────────────────────────
        cpu->ejecutando = true;

        while (cpu->ejecutando) {

            // FETCH
            Instruccion inst = fetch(cpu);
            if (inst.op == TOTAL_ENUM) {
                log_error(cpu->logger, "[HILO2] Instrucción inválida");
                cpu->ejecutando = false;
                break;
            }

            // DECODE + EXECUTE
            decode_execute(cpu, &inst);

            if (inst.val1) free(inst.val1);
            if (inst.val2) free(inst.val2);

            if (!cpu->ejecutando){     
                break;                  
            }                     // funciona no lo toquen     

            // CHECK INTERRUPT — después de ejecutar
            atender_interrupciones(cpu);


        }

        log_info(cpu->logger, "[HILO2] PID=%d terminó ciclo", pid_actual);
        
        pthread_mutex_lock(&cpu->mutex_interrupcion);
        cpu->interrupcion_pendiente = false;
        cpu->pid_interrumpido = -1;
        pthread_mutex_unlock(&cpu->mutex_interrupcion);

        if (cpu->contexto != NULL ) {
            free(cpu->contexto);
            cpu->contexto = NULL;
        }
        if (cpu->tabla_segmentos != NULL ) {
            list_destroy_and_destroy_elements(cpu->tabla_segmentos, free);
            cpu->tabla_segmentos = NULL;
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
        log_info(cpu->logger, "## Interrupción recibida");

        enviar_contexto_a_km(cpu);

        pthread_mutex_lock(&cpu->mutex_interrupcion);
        cpu->interrupcion_pendiente = false;
        cpu->pid_interrumpido       = -1;
        pthread_mutex_unlock(&cpu->mutex_interrupcion);

        cpu->ejecutando = false;
        notificar_desalojo(cpu, CPU_LIBRE);

    }else if(hay_int && pid_interrupcion != cpu->pid_proceso){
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

    t_list* resp = recibir_paquete(cpu->socket_kernel_memory);
    
    if (resp == NULL) {
        log_error(cpu->logger, "[FETCH] Sin respuesta de KM");
        return inst;
    }
    log_info(cpu->logger, "## PID: %d - FETCH - Program Counter: %d",
                 cpu->pid_proceso, cpu->contexto->pc);


    int codOp = *(int*) list_get(resp, 0);
  
    if (codOp == KM_RESPONSE_INTRUCTION) {
          
        char*  linea  = (char*) list_get(resp, 1);
        char** tokens = string_split(linea, " ");
         log_info(cpu->logger, "## test - %s",linea);

        inst.op   = parsear_operacion(tokens[0]);

        if(string_array_size(tokens) > 1 ){
            inst.val1 = (tokens[1] != NULL) ? strdup(tokens[1]) : NULL;
            inst.val2 = (tokens[2] != NULL) ? strdup(tokens[2]) : NULL;
        }else{
            inst.val2 = NULL;
        }
        for (int i = 0; tokens[i] != NULL; i++) free(tokens[i]);
        free(tokens);
    } else {
        log_error(cpu->logger, "[FETCH] op_code inesperado: %d", codOp);
    }

    list_destroy_and_destroy_elements(resp, free);
    return inst;
}





void decode_execute(t_cpu* cpu, Instruccion* inst)
{
    instr_handler fn = tabla[inst->op];
    log_info(cpu->logger, "## PID: %d - Instrucción:%s - PC: %d", cpu->pid_proceso, nombres[inst->op], cpu->contexto->pc);
    if (fn != NULL)
        fn(cpu, inst);
    else
        log_error(cpu->logger, "[EXECUTE] Handler no definido op=%d", inst->op);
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

    t_list* resp = recibir_paquete(cpu->socket_kernel_memory);
    if (resp != NULL)
        list_destroy_and_destroy_elements(resp, free);
}


void notificar_desalojo(t_cpu* cpu, op_code codOP)
{
    t_paquete* p = crear_paquete(codOP);
    // agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    log_info(cpu->logger, "[CPU] PID=%d devuelto al Scheduler ",cpu->pid_proceso);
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

//mmu

uint32_t calcularDireccion(int direccionLogica,t_cpu * cpu ){
    // debo buscar la pagina en la tabla de segmentos
   
    int numSegmento = (int)( direccionLogica / cpu->tam_max_segemento);
    int numDesplazamineto  = direccionLogica % cpu->tam_max_segemento;
    log_debug(cpu->logger, "numSegmento: %d, desplazamiento:%d", numSegmento, numDesplazamineto);

    // me falta pedir la base con el numero de desplazamiento
    // if(numSegmento >= list_size(cpu->tabla_segmentos)){
    //     log_error(cpu->logger, "El numero de segmento es mayor a la tabla de segmentos");
    //     t_paquete* p = crear_paquete(SEG_FAULT);
    //     enviar_paquete(p, cpu->socket_scheduler);
    //     eliminar_paquete(p);
    // }
    t_segmento_serializable * segmento = NULL; 
    for(int i = 0; i < list_size(cpu->tabla_segmentos); i++){
        t_segmento_serializable * seg =list_get (cpu->tabla_segmentos, i);
        if(seg->id_segmento == numSegmento){
            log_debug(cpu->logger, "encontre el segmento");
            segmento = seg;
            break;
        }

    }
    if(segmento == NULL){
        log_error(cpu->logger, "No encontre segmento");
        return -1;
    }

    u_int32_t tamanio =  segmento->limite- segmento->base ;
    if( numDesplazamineto >= tamanio){
        log_error(cpu->logger, "El numero de desplazamiento es mayor al tamaño");
        t_paquete* p = crear_paquete(SEG_FAULT);
        enviar_paquete(p, cpu->socket_scheduler);
        eliminar_paquete(p);  return -1;
    }
    uint32_t base = segmento->base;
    log_debug(cpu->logger, "base:%d, desplazamiento:%d", base,numDesplazamineto);
    return segmento->base + numDesplazamineto;
} 

uint32_t pedirValorAMemory(t_cpu *cpu, uint32_t direFisica,uint32_t tamanio){ 
    t_paquete* paquete = crear_paquete(MS_READ); // hay que cambiar el codigo de operacion con el codigo correspondiente
    // agregar_a_paquete(paquete, &cpu->pid_proceso, sizeof(int));
    agregar_a_paquete(paquete, &direFisica, sizeof(uint32_t)); // hay que ver que valores me pide que le pase
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t)); // hay que ver que valores me pide que le pase
    enviar_paquete(paquete, cpu->socket_memory);
    eliminar_paquete(paquete);
    //esperar respuesta
    t_list* respKM = recibir_paquete(cpu->socket_memory);
    uint32_t resp = *(uint32_t*) list_get(respKM,0);
    if (resp == RESPONSE_MS_READ) {
        uint32_t valor = *(uint32_t*) list_get(respKM, 1);
        log_debug(cpu->logger, "llego el valor %d", valor);
        if (respKM) list_destroy_and_destroy_elements(respKM, free);
        log_info(cpu->logger, "PID: %d - Accion: LEER - Direccion Fisica: %u - Valor: %u", cpu->pid_proceso, direFisica, valor);
        return valor; 
    }    
    if (respKM) list_destroy_and_destroy_elements(respKM, free);

    return -1 ;
}


uint32_t obtener_tamanio_registro(t_cpu* cpu, char* nombre)
{
    if (getRegistro(cpu, nombre) != NULL) {
        return sizeof(uint8_t);  // 1
    }
    if (getRegistroExtendido(cpu, nombre) != NULL) {
        return sizeof(uint32_t); // 4
    }
    return 0; // nombre inválido
}

op_code validarOperacion(op_code operacion ){
    if(operacion == MS_READ) return RESPONSE_MS_READ;
    if(operacion == MS_WRITE) return RESPONSE_MS_WRITE_OK;

    if(operacion == KM_READ_MEM) return KM_RESPONSE_READ;
}

void *leerEnMemoria(t_cpu * cpu, int socket, op_code operacion, uint32_t direFisica, uint32_t tamanio ){
    t_paquete* paquete = crear_paquete(operacion); // hay que cambiar el codigo de operacion con el codigo correspondiente
    // agregar_a_paquete(paquete, &cpu->pid_proceso, sizeof(int));
    agregar_a_paquete(paquete, &direFisica, sizeof(uint32_t)); // hay que ver que valores me pide que le pase
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t)); // hay que ver que valores me pide que le pase
    enviar_paquete(paquete,socket);
    eliminar_paquete(paquete);

    //esperar respuesta 
    t_list* respMem = recibir_paquete(socket);
    uint32_t resp = *(uint32_t*) list_get(respMem,0);

    // uint32_t valor;
    if (resp != validarOperacion(operacion)) {
        log_error(cpu->logger, "Fallo lectura" );

        return NULL;
    }    

    //copio el valor en el buffer
    void* buffer = malloc(tamanio);
    memcpy(buffer, list_get(respMem, 1), tamanio);

    log_info(cpu->logger, "PID: %d - Accion: LEER - Direccion Fisica: %u - Valor: %u", cpu->pid_proceso, direFisica, *(uint32_t *) buffer);
    if (respMem) list_destroy_and_destroy_elements(respMem, free);
    
    return buffer;

}

void * escribirMemoria(t_cpu * cpu, int socket, op_code operacion, uint32_t direFisica, uint32_t tamanio, void * valor ){
    
    t_paquete *p = crear_paquete(operacion);
    //direccion
    agregar_a_paquete(p, &direFisica, sizeof(uint32_t) );
    //tamanio
    agregar_a_paquete(p, &tamanio, sizeof(uint32_t) );
    //valor
    agregar_a_paquete(p, valor,tamanio );

    enviar_paquete(p, socket);
    eliminar_paquete(p);

    //respueta de confirmacion 
    t_list* respMem = recibir_paquete(socket);
    uint32_t resp = *(uint32_t*) list_get(respMem,0);
    
    if(validarOperacion(operacion) == resp){
        log_info(cpu->logger, "PID: %d - Accion: ESCRIBIR - Direccion Fisica: %u - Valor: %u", cpu->pid_proceso, direFisica,  *(uint32_t*)valor);
    }
}