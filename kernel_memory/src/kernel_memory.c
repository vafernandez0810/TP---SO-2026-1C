#include "kernel_memory.h"

t_proceso_km* buscar_proceso(t_kernel_memory* km, int pid){
    for (int i = 0; i < list_size(km->procesos); i++) {
        t_proceso_km* p = list_get(km->procesos, i);
        if (p->pid == pid) return p;
    }
    return NULL;
}

char* leer_archivo(char* path)
{
    FILE* f = fopen(path, "r");
    if (f == NULL) return NULL;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);

    char* contenido = malloc(size + 1);
    fread(contenido, 1, size, f);
    contenido[size] = '\0';
    fclose(f);

    return contenido;
}

static void enviar_a_ks(t_kernel_memory* km, t_paquete* paquete) {
    pthread_mutex_lock(&km->mutex_socket_ks);
    enviar_paquete(paquete, km->socket_ks);
    pthread_mutex_unlock(&km->mutex_socket_ks);
    eliminar_paquete(paquete);
}

static void enviar_a_cpu(t_cpu_km* cpu, t_paquete* paquete){
    pthread_mutex_lock(&cpu->mutex_cpu);
    enviar_paquete(paquete, cpu->socket_cpu);
    pthread_mutex_unlock(&cpu->mutex_cpu);
    eliminar_paquete(paquete);
}

static void iniciar_operacion_exclusiva(t_kernel_memory* km) {
    pthread_mutex_lock(&km->mutex_op_exclusiva);
    km->operacion_exclusiva_en_curso = true;
    pthread_mutex_unlock(&km->mutex_op_exclusiva);
}

static void finalizar_operacion_exclusiva(t_kernel_memory* km) {
    pthread_mutex_lock(&km->mutex_op_exclusiva);
    km->operacion_exclusiva_en_curso = false;
    pthread_cond_broadcast(&km->cond_op_exclusiva);
    pthread_mutex_unlock(&km->mutex_op_exclusiva);
}
//TODO deberia ir al inicio de cada operacion
static void esperar_operacion_exclusiva(t_kernel_memory* km) {
    pthread_mutex_lock(&km->mutex_op_exclusiva);
    while (km->operacion_exclusiva_en_curso) {
        pthread_cond_wait(&km->cond_op_exclusiva, &km->mutex_op_exclusiva);
    }
    pthread_mutex_unlock(&km->mutex_op_exclusiva);
}

t_kernel_memory* inicializar_kernel_memory(int argc, char* argv[])
{
    t_kernel_memory* km = malloc(sizeof(t_kernel_memory));


    km->config         = config_create(argv[1]);
    km->log_level      = config_get_string_value(km->config, "LOG_LEVEL");
    km->puerto_escucha = config_get_string_value(km->config, "PUERTO_ESCUCHA");
    km->logger         = log_create("kernel_memory.log", "KERNEL_MEMORY", true, logLevelFromString(km->log_level));
    km->scripts_basepath  = config_get_string_value(km->config, "SCRIPTS_BASEPATH");
    km->instruccion_delay = config_get_int_value(km->config, "INSTRUCTION_DELAY");
    km->segment_max_size = config_get_int_value(km->config, "SEGMENT_MAX_SIZE");
    km->allocation_strategy = config_get_string_value(km->config, "ALLOCATION_STRATEGY");
    km->compaction_delay = config_get_int_value(km->config, "COMPACTION_DELAY");

    km->socket_ks = -1;
    km->procesos = list_create();
    km->memory_sticks = list_create();
    km->memoria_total = 0;
    km->operacion_exclusiva_en_curso = false;

    km->swap = malloc(sizeof(t_swap_km));

    km->cpus = list_create();
    pthread_mutex_init(&km->mutex_cpus, NULL);

    pthread_mutex_init(&km->mutex_procesos, NULL);
    pthread_mutex_init(&km->mutex_memory_sticks, NULL);
    pthread_mutex_init(&km->mutex_memoria_total, NULL);
    pthread_mutex_init(&km->mutex_socket_ks, NULL);
    pthread_mutex_init(&km->mutex_op_exclusiva, NULL);
    pthread_cond_init(&km->cond_op_exclusiva, NULL);

    return km;
}

void verificar_kernel_memory(t_kernel_memory* km)
{
    log_info(km->logger, "Kernel Memory Iniciado Correctamente");
    log_info(km->logger, "Nivel de log: %s", km->log_level);
    log_info(km->logger, "Puerto de Escucha: %s", km->puerto_escucha);
}
//acepta clientes y crea un hilo por conexion
void atender_conexiones(t_kernel_memory* km)
{
    int socket_escucha = km->socket; 

    while(1){
        log_info(km->logger, "Esperando Cliente...");
        int socket_cliente = esperar_cliente(socket_escucha);
        log_info(km->logger, "Cliente conectado");

        t_atender_cliente_args* args = malloc(sizeof(t_atender_cliente_args));
        args->socket = socket_cliente;
        args->km = km;

        pthread_t hilo_id;
        int hid = pthread_create(&hilo_id, NULL, hilo_atender_cliente, args);

        if(hid!=0){
            log_error(km->logger, "No se pudo crear el hilo para el cliente");
            free(args);
            close(socket_cliente);
            continue;
        }
        pthread_detach(hilo_id);
    }
}

/*
Hilo por cliente, libera arg
Espera el HANDSHAKE, segun el codOp llama al handler corespondiente
Retorna NULL al terminar
*/
void* hilo_atender_cliente (void* arg){
    t_atender_cliente_args* args = (t_atender_cliente_args*) arg;
    int socket_cliente = args->socket;
    t_kernel_memory* km = args-> km;
    free(args);
    
    // Primero HANDSHAKE para identificar al cliente.
    log_info(km->logger, "Esperando HANDSHAKE...");
    t_list* paquete = recibir_paquete(socket_cliente);

    if (paquete == NULL) {
        log_error(km->logger, "El cliente se desconectó antes del handshake");
        close(socket_cliente);
        return NULL;
    }

    int codOp = *(int*)list_get(paquete, 0);
    list_destroy_and_destroy_elements(paquete, free);

    switch(codOp)
    {
        case KS_HANDSHAKE:
            atender_kernel_scheduler(km, socket_cliente);
            return NULL;

        case SWAP_HANDSHAKE:
            atender_swap(km, socket_cliente);
            return NULL;

        case MS_HANDSHAKE:
            atender_memory_stick(km, socket_cliente);
            return NULL;

        case CPU_KM_HANDSHAKE:
            atender_cpu(km, socket_cliente);
            return NULL;

        default:
            log_info(km->logger, "Handshake inválido/código desconocido: %d", codOp);
            close(socket_cliente);
            return NULL;
    }
}

/*
Cada función de atención se queda en un loop esperando paquetes específicos de ese cliente, 
y si se desconecta, cierra el socket y termina el hilo.
Loop: recibe el paquete -> procesa segun codOp -> destruye el paquete
Cierra el socket y retorna cuando el cliente se desconecta
*/
void atender_kernel_scheduler(t_kernel_memory* km, int socket_cliente)
{
    km->socket_ks = socket_cliente;
    log_info(km->logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_cliente);
    while (1) {
        t_list* paquete = recibir_paquete(socket_cliente);
        if (paquete == NULL) {
            log_error(km->logger, "Kernel Scheduler se desconectó");
            close(socket_cliente);
            return;
        }

        int codOp = *(int*)list_get(paquete, 0);
        switch (codOp) {
            case KS_CREAR_PROCESO:
                log_info(km->logger, "KS_CREAR_PROCESO recibido");
                manejar_crear_proceso(km, socket_cliente, paquete);
                break;
            case KM_LECTURA_DATOS:
                log_info(km->logger, "KM_LECTURA_DATOS recibido (ks)");
                manejar_read_mem(km, socket_cliente, paquete);
                break;
            case KM_ESCRITURA_DATOS:
                log_info(km->logger, "KM_ESCRITURA_DATOS recibido (ks)");
                manejar_write_mem(km, socket_cliente, paquete);
                break;
            case MEM_ALLOC:
                log_info(km->logger, "KM_MEM_ALLOC recibido (ks)");
                manejar_mem_alloc(km, socket_cliente, paquete);
                break;
            case MEM_FREE:
                log_info(km->logger, "KM_MEM_FREE recibido (ks)");
                manejar_mem_free(km, socket_cliente, paquete);
                break;
            case KS_FINALIZAR_PROCESO:
                log_info(km->logger, "FINALIZAR_PROCESO recibido");
                manejar_finalizar_proceso(km, socket_cliente, paquete);
                break;
            case KS_CPUS_DESALOJADAS:
                log_info(km->logger, "KS_CPUS_DESALOJADAS, se puede iniciar compactacion");
                manejar_compactacion(km, socket_cliente);
                break;
            case KS_SUSPENDER_PROCESO:
                log_info(km->logger, "KS_SUSPENDER_PROCESO recibido");
                manejar_suspender_proceso(km, socket_cliente, paquete);
                break;
            case KS_DESUSPENDER_PROCESO:
                log_info(km->logger, "KS_DESUSPENDER_PROCESO recibido");
                manejar_desuspender_proceso(km, socket_cliente, paquete);
                break;
            default:
                log_info(km->logger, "KS opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}

void manejar_crear_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int pid = *(int*) list_get(paquete,1);
    char* path = (char*) list_get(paquete,2);

    char* path_completo = string_from_format("%s/%s", km->scripts_basepath, path);
    
    char* contenido = leer_archivo(path_completo);
    free(path_completo);

    if (contenido == NULL){
        log_error(km->logger, "No se pudo abrir el archivo: %s", path);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }

    char** instrucciones = string_split(contenido, "\n");
    free(contenido);

    int cantidad_instrucciones = 0;
    while(instrucciones[cantidad_instrucciones] != NULL){
        cantidad_instrucciones++;
    }

    t_proceso_km* proceso = malloc(sizeof(t_proceso_km));
    proceso->pid = pid;
    proceso->instrucciones = instrucciones;
    proceso->cantidad_instrucciones = cantidad_instrucciones;
    proceso->contexto = crear_contexto();
    proceso->tabla_segmentos = list_create();

    pthread_mutex_lock(&km->mutex_procesos);
    list_add(km->procesos, proceso);
    pthread_mutex_unlock(&km->mutex_procesos);

    log_info(km->logger, "## PID: %d - Proceso Creado",pid);

    t_paquete* respuesta = crear_paquete(KM_CONTEXT_OK);
    enviar_a_ks(km, respuesta);

    
}

void atender_swap(t_kernel_memory* km, int socket_cliente){
    log_info(km->logger, "## SWAP Conectado");

    t_list* paquete = recibir_paquete(socket_cliente);
    if(paquete == NULL){
        log_error(km->logger, "SWAP se desconectó antes de registrar");
        close(socket_cliente);
        return;
    }

    int codOp = *(int*) list_get(paquete, 0);
    if(codOp != SWAP_TAMANIOS){
        log_error(km->logger, "Se esperaba SWAP_TAMANIOS y llegó: %d", codOp);
        list_destroy_and_destroy_elements(paquete, free);
        close(socket_cliente);
        return;
    }

    int swap_file_size = *(int*) list_get(paquete, 1);
    int block_size = *(int*) list_get(paquete, 2);
    list_destroy_and_destroy_elements(paquete, free);

    km->swap->socket_swap = socket_cliente;
    km->swap->swap_file_size = swap_file_size;
    km->swap->block_size = block_size;
    km->swap->blocks_count = swap_file_size / block_size;
    km->swap->bloques_ocupados = list_create();
    km->swap->bitmap = calloc(km->swap->blocks_count, sizeof(bool));
    pthread_mutex_init(&km->swap->mutex_swap, NULL);
    log_info(km->logger, "## SWAP registrado: swap_file_size=%d, block_size=%d", swap_file_size, block_size);
}

// MS nunca tiene iniciativa propia, no tiene sentido que KM espere un codOp de el
// Al contrario, KM manda al MS codOp de lectura/escritura, y el MS responde con un codOp de respuesta o error.
void atender_memory_stick(t_kernel_memory* km, int socket_cliente){
    t_list* paquete = recibir_paquete(socket_cliente);
    if (paquete == NULL) {
        log_error(km->logger, "MS se desconectó antes de registrar");
        close(socket_cliente);
        return;
    }

    int codOp = *(int*)list_get(paquete, 0);
    if (codOp != MS_INFO) {
        log_error(km->logger, "Se esperaba MS_INFO y llegó: %d", codOp);
        list_destroy_and_destroy_elements(paquete, free);
        close(socket_cliente);
        return;
    }

    uint32_t tamanio = *(uint32_t*) list_get(paquete, 1);
    char* ip = (char*) list_get(paquete, 2);
    char* puerto = (char*) list_get(paquete, 3);
    registrar_memory_stick(km, socket_cliente, tamanio, ip, puerto);

    list_destroy_and_destroy_elements(paquete, free);

    notificar_memoria_disponible(km);
    /* TODO considerar el manejo de desconexion desde el recv del leer/escribir/copiar
    while (1) {
        t_list* paquete = recibir_paquete(socket_cliente);
        if (paquete == NULL) {
            manejar_desconexion_ms(km, ms);
            return;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
    */
}

void manejar_desconexion_ms (t_kernel_memory* km, t_memory_stick_km* ms){

    log_error(km->logger, "## Memory Stick offset=%u se desconectó", ms->offset_global);
    
    pthread_mutex_lock(&km->mutex_memoria_total);
    km->memoria_total -= ms->tamanio;
    pthread_mutex_unlock(&km->mutex_memoria_total);

    pthread_mutex_lock(&km->mutex_memory_sticks);
    for(int i=0; i < list_size(km->memory_sticks); i++){
        if(list_get(km->memory_sticks, i) == ms){
            list_remove(km->memory_sticks, i);
            break;
        }
    }
    pthread_mutex_unlock(&km->mutex_memory_sticks);

    pthread_mutex_destroy(&ms->mutex_ms);
    free(ms->ip);
    free(ms->puerto);
    close(ms->socket_ms);//TODO resolver este socket cliente
    free(ms);

    log_info(km->logger, "Memoria Total disponible: %u bytes", km->memoria_total);

    notificar_bsod(km);
    
}

void notificar_memoria_disponible(t_kernel_memory* km){
    //pthread_mutex_lock(&km-> mutex_memoria_total);
    //uint32_t mem_total = km -> memoria_total;
    //pthread_mutex_unlock(&km-> mutex_memoria_total);

    if(km->socket_ks == -1) return;

    t_paquete* paquete = crear_paquete(KM_MEM_DISPO);
    //agregar_a_paquete(paquete, &mem_total, sizeof(uint32_t));
    enviar_a_ks(km, paquete);
}

void notificar_bsod(t_kernel_memory* km){
    if(km->socket_ks == -1) return;
    t_paquete* paquete = crear_paquete(KM_BSOD);
    enviar_a_ks(km, paquete);
}

void registrar_memory_stick(t_kernel_memory* km, int socket_cliente, uint32_t tamanio, char* ip, char* puerto){
    t_memory_stick_km* nuevo_ms = malloc(sizeof(t_memory_stick_km));
    nuevo_ms ->socket_ms = socket_cliente;
    nuevo_ms ->tamanio = tamanio;
    nuevo_ms->ip = strdup(ip);
    nuevo_ms->puerto = strdup(puerto);
    pthread_mutex_init(&nuevo_ms -> mutex_ms, NULL);

    pthread_mutex_lock(&km->mutex_memoria_total);
    nuevo_ms -> offset_global = km->memoria_total;
    km->memoria_total += tamanio;
    pthread_mutex_unlock(&km->mutex_memoria_total);

    pthread_mutex_lock(&km->mutex_cpus);
    pthread_mutex_lock(&km->mutex_memory_sticks);

    list_add(km->memory_sticks, nuevo_ms);
    for (int i = 0; i < list_size(km->cpus); i++){
        t_cpu_km* c = list_get(km->cpus, i);
        notificar_ms_cpu(km, c, nuevo_ms);
    }

    pthread_mutex_unlock(&km->mutex_memory_sticks);
    pthread_mutex_unlock(&km->mutex_cpus);

    log_info(km->logger, "## Memory Stick de %u bytes Conectada", tamanio);
    log_info(km->logger, "Memoria Total disponible: %u bytes", km->memoria_total);
}

void atender_cpu(t_kernel_memory* km, int socket_cliente){
    while (1) {
        t_list* paquete = recibir_paquete(socket_cliente);
        if (paquete == NULL) {
            log_error(km->logger, "CPU se desconectó");
            manejar_desconexion_cpu(km, socket_cliente);
            return;
        }

        int codOp = *(int*)list_get(paquete, 0);
        switch (codOp) {
            case CPU_ID:
                log_info(km->logger, "CPU_ID recibido");
                registrar_cpu(km, socket_cliente, paquete);
                break;
            case KM_FETCH_INSTRUCTION:
                log_info(km->logger, "KM_FETCH_INSTRUCTION recibido");
                manejar_fetch_instruction(km, socket_cliente, paquete);
                break;
            case KM_GET_CONTEXTO:
                log_info(km->logger, "KM_GET_CONTEXTO recibido");
                manejar_get_contexto(km, socket_cliente, paquete);
                break;
            case KM_SET_CONTEXTO:
                log_info(km->logger, "kM_SET_CONTEXTO recibido");
                manejar_set_contexto(km, socket_cliente, paquete);
                break;
                /* las habia hecho para movin movout pero son directas CPU->MS
            case KM_LECTURA_DATOS:
                log_info(km->logger, "KM_LECTURA_DATOS recibido (cpu)");
                manejar_read_mem(km, socket_cliente, paquete);
                break;
            case KM_ESCRITURA_DATOS:
                log_info(km->logger, "KM_ESCRITURA_DATOS recibido (cpu)");
                manejar_write_mem(km, socket_cliente, paquete);
                break;
                */
            default:
                log_info(km->logger, "CPU opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}

void registrar_cpu(t_kernel_memory*km, int socket_cliente, t_list* paquete){
    int cpu_id = *(int*) list_get(paquete, 1);

    t_cpu_km* cpu = malloc(sizeof(t_cpu_km));
    cpu->id = cpu_id;
    cpu->socket_cpu = socket_cliente;
    pthread_mutex_init(&cpu->mutex_cpu, NULL);  

    t_paquete* p_tms = crear_paquete(KM_TMS);
    agregar_a_paquete(p_tms, &km->segment_max_size, sizeof(uint32_t));
    enviar_a_cpu(cpu, p_tms);

    pthread_mutex_lock(&km->mutex_cpus);
    pthread_mutex_lock(&km->mutex_memory_sticks);

    list_add(km->cpus, cpu);
    for (int i = 0; i < list_size(km->memory_sticks); i++){
        t_memory_stick_km* ms = list_get(km->memory_sticks, i);
        notificar_ms_cpu(km, cpu, ms);
    }

    pthread_mutex_unlock(&km->mutex_memory_sticks);
    pthread_mutex_unlock(&km->mutex_cpus);

    log_info(km->logger, "## CPU %d Conectada", cpu_id);
    
}

void notificar_ms_cpu(t_kernel_memory* km, t_cpu_km* cpu, t_memory_stick_km* ms){
    t_paquete* paquete = crear_paquete(MS_CONECTADO);
    agregar_a_paquete(paquete, ms->ip, strlen(ms->ip) + 1);
    agregar_a_paquete(paquete, ms->puerto, strlen(ms->puerto) + 1);
    agregar_a_paquete(paquete, &ms->tamanio, sizeof(uint32_t));
    agregar_a_paquete(paquete, &ms->offset_global, sizeof(uint32_t));
    enviar_a_cpu(cpu, paquete);
}

void notificar_ms_a_todas_cpus(t_kernel_memory* km, t_memory_stick_km* ms){
    pthread_mutex_lock(&km->mutex_cpus);
    for (int i = 0; i < list_size(km->cpus); i++){
        t_cpu_km* c = list_get(km->cpus, i);
        t_paquete* paquete = crear_paquete(MS_CONECTADO);
        agregar_a_paquete(paquete, ms->ip, strlen(ms->ip) + 1);
        agregar_a_paquete(paquete, ms->puerto, strlen(ms->puerto) + 1);
        agregar_a_paquete(paquete, &ms->tamanio, sizeof(uint32_t));
        agregar_a_paquete(paquete, &ms->offset_global, sizeof(uint32_t));
        enviar_a_cpu(c, paquete);
    }
    pthread_mutex_unlock(&km->mutex_cpus);
}

t_cpu_km* buscar_cpu(t_kernel_memory* km, int socket){
    t_cpu_km* resultado = NULL;
    pthread_mutex_lock(&km->mutex_cpus);
    for(int i =0; i< list_size(km->cpus); i++){
        t_cpu_km* cpu = list_get(km->cpus, i);
        if(cpu->socket_cpu == socket){
            resultado = cpu;
            break;
        }
    }
    pthread_mutex_unlock(&km->mutex_cpus);
    return resultado;
}

void manejar_desconexion_cpu(t_kernel_memory* km, int socket_cliente){
    t_cpu_km* cpu = buscar_cpu(km, socket_cliente);
    if (cpu == NULL) {
        log_error(km->logger, "Desconexión de CPU con socket %d, pero no estaba registrada", socket_cliente);
        close(socket_cliente);
        return;
    }

    log_error(km->logger, "## CPU ID: %d se desconectó", cpu->id);

    pthread_mutex_lock(&km->mutex_cpus);
    for(int i=0; i < list_size(km->cpus); i++){
        if(list_get(km->cpus, i) == cpu){
            list_remove(km->cpus, i);
            break;
        }
    }
    pthread_mutex_unlock(&km->mutex_cpus);

    pthread_mutex_destroy(&cpu->mutex_cpu);
    close(cpu->socket_cpu);
    free(cpu);
}

void manejar_fetch_instruction(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int pid_fetch = *(int*) list_get(paquete,1);
    uint32_t pc = *(uint32_t*) list_get(paquete,2);
    usleep(km->instruccion_delay * 1000);

    t_cpu_km* cpu = buscar_cpu(km, socket_cliente);

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid_fetch);

    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "Proceso con PID %d no encontrado en fetch", pid_fetch);
        if(cpu != NULL) {
            t_paquete* error = crear_paquete(KM_ERROR);
            enviar_a_cpu(cpu, error);
        }
        return;
    }

    if (pc >= proceso->cantidad_instrucciones) {
        log_error(km->logger, "PC %d fuera de rango para PID %d. Total: %d", pc, pid_fetch, proceso->cantidad_instrucciones);
        pthread_mutex_unlock(&km->mutex_procesos);
        if(cpu != NULL) {
            t_paquete* error = crear_paquete(KM_ERROR);
            enviar_a_cpu(cpu, error);
        }
        return;
    }

    char* instruccion = proceso->instrucciones[pc];

    log_info(km->logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s", pid_fetch, pc, instruccion);

    t_paquete* respuesta = crear_paquete(KM_RESPONSE_INTRUCTION);
    agregar_a_paquete(respuesta, instruccion, strlen(instruccion) + 1);

    pthread_mutex_unlock(&km->mutex_procesos);

    if(cpu != NULL){
        enviar_a_cpu(cpu, respuesta);
    } else {
        eliminar_paquete(respuesta);
        log_error(km->logger, "CPU con socket %d no encontrada al enviar instrucción", socket_cliente);
    }
}

void manejar_get_contexto(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int pid = *(int*) list_get(paquete,1);
    
    t_cpu_km* cpu = buscar_cpu(km, socket_cliente);

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid);

    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "Proceso con PID %d no encontrado", pid);
        t_paquete* error = crear_paquete(KM_ERROR);
        if (cpu != NULL) {
            enviar_a_cpu(cpu, error);
        } else {
            eliminar_paquete(error);
            log_error(km->logger, "CPU con socket %d no encontrada al enviar error", socket_cliente);
        }
        return;
    }

    t_contexto* contexto = proceso->contexto;
    t_list* tabla_segmentos = proceso->tabla_segmentos;


    //log_info(km->logger, "## PID: %d - Contexto de ejecucion: PC: %d - AX: %d - BX: %d - CX: %d - DX: %d - EAX: %d - EBX: %d - ECX: %d - EDX: %d - SI: %d - DI: %d",
    //         pid, contexto->pc, contexto->ax, contexto->bx, contexto->cx, contexto->dx, contexto->eax, contexto->ebx, contexto->ecx, contexto->edx, contexto->si, contexto->di);
    
    t_buffer* buffer = serializar_contexto(contexto, tabla_segmentos);
    pthread_mutex_unlock(&km->mutex_procesos);

    t_paquete* respuesta = crear_paquete(KM_RESPONSE_CONTEXTO);
    agregar_a_paquete(respuesta, buffer->stream, buffer->size);

    if(cpu != NULL){
        enviar_a_cpu(cpu, respuesta);
        liberar_buffer_contexto(buffer);
    } else {
        eliminar_paquete(respuesta);
        liberar_buffer_contexto(buffer);
        log_error(km->logger, "CPU con socket %d no encontrada al enviar contexto", socket_cliente);
    }
    log_info(km->logger, "## Contexto de PID %d enviado", pid);

}

void manejar_set_contexto(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int pid = *(int*) list_get(paquete,1);
    void* streamDatos = list_get(paquete, 2);
    t_cpu_km* cpu = buscar_cpu(km, socket_cliente);

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid);
    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "Proceso con PID %d no encontrado", pid);
        t_paquete* error = crear_paquete(KM_ERROR);
        if (cpu != NULL) {
            enviar_a_cpu(cpu, error);
        } else {
            eliminar_paquete(error);
            log_error(km->logger, "CPU con socket %d no encontrada al enviar error", socket_cliente);
        }
        return;
    }
    
    t_contexto_ejecucion* contexto_ejecucion = deserializar_contexto(streamDatos); //nuevo contexto q hace un nuevo malloc
    free(proceso->contexto); //libera el contexto anterior para evitar memory leak
    proceso->contexto = contexto_ejecucion->contexto;

    list_destroy_and_destroy_elements(proceso->tabla_segmentos, free); //libera la tabla de segmentos anterior para evitar memory leak
    proceso->tabla_segmentos = list_create();
    
    for (int i = 0; i < contexto_ejecucion->cantidad_segmentos; i++){
        t_segmento_km* seg = malloc(sizeof(t_segmento_km));
        seg->id_segmento = contexto_ejecucion->segmentos[i].id_segmento;
        seg->base        = contexto_ejecucion->segmentos[i].base;
        seg->limite      = contexto_ejecucion->segmentos[i].limite;
        list_add(proceso->tabla_segmentos, seg);
    }
    pthread_mutex_unlock(&km->mutex_procesos);

    //log_info(km->logger, "## PID: %d - Contexto de ejecucion: PC: %d - AX: %d - BX: %d - CX: %d - DX: %d - EAX: %d - EBX: %d - ECX: %d - EDX: %d - SI: %d - DI: %d",
    //    pid, proceso->contexto->pc, proceso->contexto->ax, proceso->contexto->bx, proceso->contexto->cx, proceso->contexto->dx, proceso->contexto->eax, proceso->contexto->ebx, proceso->contexto->ecx, proceso->contexto->edx, proceso->contexto->si, proceso->contexto->di);
    

    free(contexto_ejecucion->segmentos);
    free(contexto_ejecucion);

    t_paquete* respuesta = crear_paquete(KM_OK);//considerar usar un copOp de error, hablar con marcus
    if(cpu != NULL){
        enviar_a_cpu(cpu, respuesta);
    } else {
        eliminar_paquete(respuesta);
        log_error(km->logger, "CPU con socket %d no encontrada al enviar respuesta de set_contexto", socket_cliente);
    }
}

t_memory_stick_km* buscar_ms(t_kernel_memory* km, uint32_t dir_fisica){
    t_memory_stick_km* ms_buscado = NULL;

    pthread_mutex_lock(&km->mutex_memory_sticks);
    for (int i = 0; i < list_size(km->memory_sticks); i++){
        t_memory_stick_km* ms = list_get(km->memory_sticks, i);
        if(dir_fisica >= ms->offset_global && dir_fisica < ms->offset_global + ms->tamanio){
            ms_buscado = ms;
            break;
        }
    }
    pthread_mutex_unlock(&km->mutex_memory_sticks);

    return ms_buscado;
}

static bool comparar_por_base(void* a, void* b){
    return ((t_segmento_km*)a)->base < ((t_segmento_km*)b)->base;
}

t_hueco buscar_hueco(t_kernel_memory* km, uint32_t tamanio) {
    t_hueco resultado = {HUECO_SIN_MEMORIA,0};
    t_list* todos = list_create();

    //pthread_mutex_lock(&km->mutex_procesos);
    for (int i = 0; i < list_size(km->procesos); i++) {
        t_proceso_km* proc = list_get(km->procesos, i);
        for (int j = 0; j < list_size(proc->tabla_segmentos); j++) {
            list_add(todos, list_get(proc->tabla_segmentos, j));
        }
    }
    //pthread_mutex_unlock(&km->mutex_procesos);

    list_sort(todos, comparar_por_base);

    pthread_mutex_lock(&km->mutex_memoria_total);
    uint32_t mem_total = km->memoria_total;
    pthread_mutex_unlock(&km->mutex_memoria_total);

    bool best_fit = (strcmp(km->allocation_strategy, "BEST") == 0);
    int32_t  mejor_base  = -1;
    uint32_t mejor_tamanio  = best_fit ? UINT32_MAX : 0;

    uint32_t total_libre = 0;
    uint32_t fin_anterior = 0;
    int tam_tot_seg = list_size(todos);

    for (int i = 0; i <= tam_tot_seg; i++) {
        uint32_t gap_inicio = fin_anterior;
        uint32_t gap_fin = (i < tam_tot_seg) ? ((t_segmento_km*)list_get(todos, i))->base : mem_total;

        if (gap_fin > gap_inicio){
            uint32_t tam_gap = gap_fin - gap_inicio;
            total_libre += tam_gap;

            if (tam_gap >= tamanio) {
                if (best_fit && tam_gap < mejor_tamanio) {
                    mejor_tamanio = tam_gap;
                    mejor_base    = gap_inicio;
                } else if (!best_fit && tam_gap > mejor_tamanio) {
                    mejor_tamanio = tam_gap;
                    mejor_base    = gap_inicio;
                }
            }
        }
        if (i < tam_tot_seg){
            t_segmento_km* seg = list_get(todos, i);
            if (seg->limite > fin_anterior) {
                fin_anterior = seg->limite;
            }
        }
    }

    list_destroy(todos); // solo destruye la lista, no los elementos (son punteros compartidos)
    
    if (mejor_base != -1) {
        resultado.resultado = HUECO_ENCONTRADO;
        resultado.base      = (uint32_t)mejor_base;
    } else if (total_libre >= tamanio) {
        resultado.resultado = HUECO_REQUIERE_COMPACTACION;
    } else {
        resultado.resultado = HUECO_SIN_MEMORIA;
    }

    return resultado;
}

void manejar_mem_alloc(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    esperar_operacion_exclusiva(km);
    
    int pid = *(int*) list_get(paquete, 1);
    int id_segmento = *(int*) list_get(paquete, 2);
    uint32_t tamanio = *(uint32_t*) list_get(paquete,3);

    if (tamanio > (uint32_t) km->segment_max_size){
        log_error(km->logger, "PID %d - Segmento %d excede SEGMENT_MAX_SIZE (%u > %d)", pid, id_segmento, tamanio, km->segment_max_size);
        t_paquete* error = crear_paquete(KM_ERROR);//TODO pensar otro codOp especifico
        enviar_a_ks(km, error);
        return;
    }

    //pthread_mutex_lock(&km->mutex_memoria_total);//GENERA DEADLOCK
    pthread_mutex_lock(&km->mutex_procesos);
    
    t_hueco hueco = buscar_hueco(km, tamanio);
    
    if(hueco.resultado == HUECO_ENCONTRADO){
        t_proceso_km* proceso = buscar_proceso(km, pid);
        if (proceso == NULL){
            pthread_mutex_unlock(&km->mutex_procesos);
            log_error(km->logger, "PID %d no encontrado al crear segmento", pid);
            t_paquete* error = crear_paquete(KM_ERROR);//TODO pensar otro codOp especifico
            enviar_a_ks(km, error);
            return;
        }
        log_info(km->logger, "CREO SEGMENTO: PID: %d - ID: %d - Base: %u - Limite: %u", pid, id_segmento, hueco.base, hueco.base + tamanio);
        t_segmento_km* nuevo_seg = malloc(sizeof(t_segmento_km));
        nuevo_seg-> id_segmento = id_segmento;
        nuevo_seg-> base = hueco.base;
        nuevo_seg-> limite = hueco.base + tamanio;
        list_add(proceso->tabla_segmentos, nuevo_seg);
    }
    pthread_mutex_unlock(&km->mutex_procesos);
    //pthread_mutex_unlock(&km->mutex_memoria_total);

    switch(hueco.resultado){
        case HUECO_ENCONTRADO:
            log_info(km->logger, "## PID: %d - Segmento Creado ID: %d - Tamaño: %u", pid, id_segmento, tamanio);
            t_paquete* ok = crear_paquete(KM_OK);//TODO cambiar codOp: posible: KM_ALLOC_OK
            enviar_a_ks(km, ok);
            break;

        case HUECO_REQUIERE_COMPACTACION:
            log_info(km->logger, "PID %d - Segmento %d requiere compactación", pid, id_segmento);
            iniciar_operacion_exclusiva(km);
            t_paquete* compactar = crear_paquete(KM_COMPACTAR);
            enviar_a_ks(km, compactar);
            break;

        case HUECO_SIN_MEMORIA:
            log_error(km->logger, "PID %d - Sin memoria para segmento %d (tamanio %u)", pid, id_segmento, tamanio);
            t_paquete* error = crear_paquete(KM_OUT_OF_MEMORY);
            enviar_a_ks(km, error);
            break;
    }
}

void manejar_mem_free(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    esperar_operacion_exclusiva(km);

    int pid = *(int*) list_get(paquete, 1);
    int id_segmento_buscado = *(int*) list_get(paquete, 2);

    pthread_mutex_lock(&km->mutex_procesos);

    t_proceso_km* proceso = buscar_proceso(km, pid);

    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "PID %d no encontrado al eliminar segmento %d", pid, id_segmento_buscado);
        t_paquete* error = crear_paquete(KM_ERROR);//TODO pensar codOp especifico
        enviar_a_ks(km, error);
        return;
    }

    bool encontrado = false;
    uint32_t base_libre = 0;
    uint32_t tamanio_liberado = 0;

    for(int i =0; i < list_size(proceso->tabla_segmentos); i++){
        t_segmento_km* seg = list_get(proceso->tabla_segmentos, i);
        if(seg->id_segmento == id_segmento_buscado){
            base_libre = seg->base;
            tamanio_liberado = seg->limite - seg->base;
            list_remove_and_destroy_element(proceso->tabla_segmentos, i, free);
            encontrado = true;
            break;
        }
    }

    pthread_mutex_unlock(&km->mutex_procesos);

    if (!encontrado){
        log_error(km->logger, "PID %d - Segmento %d no encontrado para eliminar", pid, id_segmento_buscado);
        t_paquete* error = crear_paquete(KM_ERROR); //TODO pensar codOp especifico
        enviar_a_ks(km, error);
        return;
    }

    void* limpieza = calloc(1, tamanio_liberado);
    bool limpieza_ok = escribir_fisico(km, base_libre, tamanio_liberado, limpieza);
    free(limpieza);
    if(!limpieza_ok){
        log_error(km->logger, "PID %d - Error al limpiar memoria fisica del segmento %d", pid, id_segmento_buscado);
    }

    log_info(km->logger, "## PID: %d - Segmento %d eliminado", pid, id_segmento_buscado);

    t_paquete* ok = crear_paquete(KM_OK);
    enviar_a_ks(km, ok);

    notificar_memoria_disponible(km);
}

void manejar_finalizar_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    esperar_operacion_exclusiva(km);
    int pid = *(int*) list_get(paquete, 1);

    pthread_mutex_lock(&km->mutex_procesos);

    //log_info(km->logger, "## DEBUG - Procesos ANTES de finalizar PID %d (total: %d)", pid, list_size(km->procesos));

    int index = -1;
    t_proceso_km* proceso = NULL;

    for(int i = 0; i < list_size(km->procesos); i++){
        t_proceso_km* proc = list_get(km->procesos, i);
        if(proc->pid == pid){ 
            index = i;
            proceso = proc;
            break;
        }
    }

    if(proceso ==NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "PID %d no encontrado al finalizar proceso", pid);
        t_paquete* error = crear_paquete(KM_ERROR);//TODO pensar codOp
        enviar_a_ks(km, error);
        return;
    }

    list_remove(km->procesos, index);
    
    if(proceso->tabla_segmentos != NULL){
        for(int i = 0; i < list_size(proceso->tabla_segmentos); i++){
            t_segmento_km* seg = list_get(proceso->tabla_segmentos, i);
            uint32_t base_libre = seg->base;
            uint32_t tamanio_liberado = seg->limite - seg->base;

            void* limpieza = calloc(1, tamanio_liberado);
            bool limpieza_ok = escribir_fisico(km, base_libre, tamanio_liberado, limpieza);
            free(limpieza);
            if(!limpieza_ok){
                log_error(km->logger, "PID %d - Error al limpiar memoria fisica del segmento %d", pid, seg->id_segmento);
            }

            free(seg);
        }
        list_destroy(proceso->tabla_segmentos);
    }

    if(proceso->instrucciones !=NULL){
        for(int i = 0; i < proceso->cantidad_instrucciones; i++){
            free(proceso->instrucciones[i]);
        }
        free(proceso->instrucciones);
    }

    if(proceso->contexto != NULL){
        free(proceso->contexto);
    }

    // --- NUEVO: Limpieza de estructuras en SWAP ---
    pthread_mutex_lock(&km->swap->mutex_swap);
    for(int i = 0; i < list_size(km->swap->bloques_ocupados); i++) {
        t_bloque_swap* bloque = list_get(km->swap->bloques_ocupados, i);
        
        if(bloque->pid == pid) {
            // 1. Liberamos el espacio lógico en el archivo de SWAP
            km->swap->bitmap[bloque->nro_bloque] = false; 
            
            // 2. Destruimos la estructura dinámica y la sacamos de la lista
            list_remove_and_destroy_element(km->swap->bloques_ocupados, i, free);
            
            // 3. Retrocedemos el índice porque la lista se achicó
            i--; 
        }
    }
    pthread_mutex_unlock(&km->swap->mutex_swap);

    free(proceso);

    pthread_mutex_unlock(&km->mutex_procesos);

    log_info(km->logger, "## PID: %d - Proceso Finalizado", pid);
    
    //log_info(km->logger, "## DEBUG - Procesos DESPUES de finalizar PID %d (total: %d)", pid,  list_size(km->procesos));

    t_paquete* ok = crear_paquete(KM_OK);
    enviar_a_ks(km, ok);

}

void manejar_compactacion(t_kernel_memory* km, int socket_cliente){
    log_info(km->logger, "##Inicio compactacion");
    usleep(km->compaction_delay * 1000);
    t_list* todos = list_create();

    pthread_mutex_lock(&km->mutex_procesos);

    //1 recolectar todos segmentos con refe a su proc
    for (int i = 0; i < list_size(km->procesos); i++) {
        t_proceso_km* proc = list_get(km->procesos, i);
        for (int j = 0; j < list_size(proc->tabla_segmentos); j++) {
            list_add(todos, list_get(proc->tabla_segmentos, j));
        }
    }

    //2 ordenar por base actual
    list_sort(todos, comparar_por_base);

    //3 reasignar bases en forma contigua, desde 0
    uint32_t cursor = 0;

    //4 copiar datos en los memory sticks, leer del ms viejo y escribir en el nuevo
    for (int i = 0; i < list_size(todos); i++){
        t_segmento_km* seg = list_get(todos, i);
        uint32_t base_vieja = seg->base;
        uint32_t tamanio = seg->limite - seg->base;

        if(base_vieja !=cursor){
            uint32_t movido = 0;
            while(movido < tamanio){
                uint32_t dir_origen = base_vieja + movido;
                uint32_t dir_final = cursor + movido;

                t_memory_stick_km* ms_origen = buscar_ms(km, dir_origen);
                t_memory_stick_km* ms_destino = buscar_ms(km, dir_final);

                if (ms_origen == NULL || ms_destino == NULL) {
                    log_error(km->logger, "Compactacion: MS no encontrado origen=%u destino=%u", dir_origen, dir_final);
                    break;
                }

                uint32_t desplazamiento_origen = dir_origen - ms_origen->offset_global;
                uint32_t desplazamiento_final = dir_final - ms_destino->offset_global;

                uint32_t espacio_restante_origen = ms_origen->tamanio - desplazamiento_origen;
                uint32_t espacio_restante_destino = ms_destino->tamanio - desplazamiento_final;
                uint32_t restante_por_mover = tamanio - movido;

                uint32_t trozo = restante_por_mover;
                if(espacio_restante_origen < trozo) trozo = espacio_restante_origen;
                if(espacio_restante_destino < trozo) trozo = espacio_restante_destino;
                
                log_info(km->logger, "Compactacion: movido=%u dir_origen=%u dir_final=%u ms_origen_offset=%u ms_destino_offset=%u trozo=%u",
                        movido, dir_origen, dir_final, ms_origen->offset_global, ms_destino->offset_global, trozo);


                void* datos = leer_de_ms(km, ms_origen, desplazamiento_origen, trozo);
                if(datos == NULL){
                    log_error(km->logger, "Compactacion: Error al leer de MS origen=%u", dir_origen);
                    break;
                }

                bool ok = escribir_en_ms(km, ms_destino, desplazamiento_final, datos, trozo);
                free(datos);
                if(!ok){
                    log_error(km->logger, "Compactacion: Error al escribir en MS destino=%u", dir_final);
                    break;
                }

                movido += trozo;
            }
            //5 actualizar tabla de segmentos de cada proc
            seg->base = cursor;
            seg->limite = cursor + tamanio;
        }
        cursor += tamanio;
    }
    list_destroy(todos);

    pthread_mutex_unlock(&km->mutex_procesos);

    log_info(km->logger, "##Fin compactacion");
    t_paquete* ok = crear_paquete(KM_COMPACTACION_OK);
    enviar_a_ks(km, ok);

    notificar_memoria_disponible(km);

    finalizar_operacion_exclusiva(km);
}

void manejar_read_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    uint32_t pid  = *(uint32_t*)list_get(paquete, 1);
    uint32_t dir_logica = *(uint32_t*)list_get(paquete, 2);
    uint32_t tamanio = *(uint32_t*)list_get(paquete, 3);

    pthread_mutex_lock(&km->mutex_procesos);
    
    t_proceso_km* proceso = buscar_proceso(km, pid);
    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }
    uint32_t dir_fisica = traducir_dir_logica(km, proceso, dir_logica, tamanio);

    pthread_mutex_unlock(&km->mutex_procesos);

    if (dir_fisica == UINT32_MAX) {
        log_error(km->logger, "## PID: %u - Segmentation Fault en lectura dir_logica=%u", pid, dir_logica);
        t_paquete* seg_fault = crear_paquete(KM_SEG_FAULT);
        enviar_a_ks(km, seg_fault);
        return;
    }

    log_info(km->logger, "## PID: %u - Lectura - Dir. Fisica: %u - Tamanio: %u", pid, dir_fisica, tamanio);

    /*
    void* resultado = malloc(tamanio);
    uint32_t leido;
    while(leido < tamanio){
        uint32_t dir_actual = dir_fisica + leido;

        t_memory_stick_km* ms = buscar_ms(km, dir_actual);
        if(ms == NULL){
            log_error(km->logger, "No se encontró MS con esa direccion fisica");
            free(resultado);
            t_paquete* error = crear_paquete(KM_ERROR);//TODO considerar error mas especifico 
            enviar_a_ks(km, error);
            return;
        }

        uint32_t direccion_local = dir_actual - ms->offset_global;
        uint32_t esp_restante_en_ms = ms->tamanio - direccion_local;
        uint32_t restante_escribir = tamanio - leido;
        uint32_t lectura = (esp_restante_en_ms < restante_escribir) ? esp_restante_en_ms : restante_escribir;

        void* lectura_parcial = leer_de_ms(km, ms, direccion_local, lectura);
        if(lectura_parcial == NULL){
            free(resultado);
            log_error(km->logger, "Error al leer del Memory Stick");
            t_paquete* error = crear_paquete(KM_ERROR);//TODO considerar error mas específico
            enviar_a_ks(km, error);
            return;
        }

        memcpy(resultado + leido, lectura_parcial, lectura);
        free(lectura_parcial);

        leido += lectura;
    }
    */
    
    void* datos = leer_fisico(km, dir_fisica, tamanio);
    if(datos == NULL){
        log_error(km->logger, "Error al leer de la memoria fisica");
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }
    t_paquete* resp = crear_paquete(KM_RESPONSE_READ);
    agregar_a_paquete(resp, datos, tamanio);
    enviar_a_ks(km, resp);
    free(datos);
}

void* leer_fisico(t_kernel_memory* km, uint32_t dir_fisica, uint32_t tamanio){
    void* resultado = malloc(tamanio);
    uint32_t leido = 0;

    while(leido < tamanio){
        uint32_t dir_actual = dir_fisica + leido;

        t_memory_stick_km* ms = buscar_ms(km, dir_actual);
        if(ms == NULL){
            log_error(km->logger, "leer_fisico: MS no encontrado para dir=%u", dir_actual);
            free(resultado);
            return NULL;
        }

        uint32_t direccion_local = dir_actual - ms->offset_global;
        uint32_t esp_restante_en_ms = ms->tamanio - direccion_local;
        uint32_t restante_escribir = tamanio - leido;
        uint32_t lectura = (esp_restante_en_ms < restante_escribir) ? esp_restante_en_ms : restante_escribir;

        void* lectura_parcial = leer_de_ms(km, ms, direccion_local, lectura);
        if(lectura_parcial == NULL){
            free(resultado);
            log_error(km->logger, "Error al leer del Memory Stick");
            return NULL;
        }

        memcpy(resultado + leido, lectura_parcial, lectura);
        free(lectura_parcial);
        leido += lectura;
    }
    return resultado;
}

void* leer_de_ms (t_kernel_memory* km, t_memory_stick_km* ms, uint32_t direccion_local, uint32_t tamanio){

    pthread_mutex_lock(&ms->mutex_ms);

    t_paquete* paquete = crear_paquete(MS_READ);
    agregar_a_paquete(paquete, &direccion_local, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    enviar_paquete(paquete, ms->socket_ms);
    eliminar_paquete(paquete);

    t_list* respuesta = recibir_paquete(ms->socket_ms);
    if(respuesta == NULL){
        pthread_mutex_unlock(&ms->mutex_ms);
        manejar_desconexion_ms(km, ms);
        return NULL;
    }
    int codOp = *(int*)list_get(respuesta, 0);
    if(codOp != RESPONSE_MS_READ){
        pthread_mutex_unlock(&ms->mutex_ms);
        log_error(km->logger, "Se esperaba MS_RESPONSE_READ y llegó: %d", codOp);
        list_destroy_and_destroy_elements(respuesta, free);
        //TODO considerar otros opCod o manejar la desconexion
        return NULL;
    }

    void* datos = malloc(tamanio);
    memcpy(datos, list_get(respuesta, 1), tamanio);
    list_destroy_and_destroy_elements(respuesta, free);

    pthread_mutex_unlock(&ms->mutex_ms);

    return datos;
}

void manejar_write_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    uint32_t pid  = *(uint32_t*)list_get(paquete, 1);
    uint32_t dir_logica = *(uint32_t*)list_get(paquete, 2); 
    uint32_t tamanio = *(uint32_t*)list_get(paquete, 3);
    void* datos = list_get(paquete, 4);

    pthread_mutex_lock(&km->mutex_procesos);
    
    t_proceso_km* proceso = buscar_proceso(km, pid);
    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }
    uint32_t dir_fisica = traducir_dir_logica(km, proceso, dir_logica, tamanio);
    
    pthread_mutex_unlock(&km->mutex_procesos);

    if (dir_fisica == UINT32_MAX) {
        log_error(km->logger, "## PID: %u - Segmentation Fault en lectura dir_logica=%u", pid, dir_logica);
        t_paquete* seg_fault = crear_paquete(KM_SEG_FAULT);
        enviar_a_ks(km, seg_fault);
        return;
    }

    log_info(km->logger, "## PID: %u - Escritura - Dir. Fisica: %u - Tamanio: %u", pid, dir_fisica, tamanio);

    /*
    uint32_t escrito = 0;

    while(escrito < tamanio){
        uint32_t dir_actual = dir_fisica + escrito;

        t_memory_stick_km* ms = buscar_ms(km, dir_actual);
        if(ms == NULL){
            log_error(km->logger, "No se encontró MS con esa direccion fisica");
            t_paquete* error = crear_paquete(KM_ERROR);//TODO considerar error mas específico 
            enviar_a_ks(km, error); 
            return;
        }

        uint32_t direccion_local = dir_actual - ms->offset_global;
        uint32_t esp_restante_en_ms = ms->tamanio - direccion_local;
        uint32_t restante_escribir = tamanio - escrito;
        uint32_t escritura = (esp_restante_en_ms < restante_escribir) ? esp_restante_en_ms : restante_escribir;

        bool resultado = escribir_en_ms(km, ms, direccion_local, (char*)datos + escrito, escritura);

        if(!resultado){
            t_paquete* error = crear_paquete(KM_ERROR);//TODO considerar error mas específico
            enviar_a_ks(km, error);
            return;
        }

        escrito += escritura;
    }
    */
    bool escrito_ok = escribir_fisico(km, dir_fisica, tamanio, datos);
    if(!escrito_ok){
        log_error(km->logger, "Error al escribir en la memoria fisica");
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }
    t_paquete* resp = crear_paquete(KM_OK);
    enviar_a_ks(km, resp);
}

bool escribir_fisico(t_kernel_memory* km, uint32_t dir_fisica, uint32_t tamanio, void* datos){
    uint32_t escrito = 0;

    while(escrito < tamanio){
        uint32_t dir_actual = dir_fisica + escrito;

        t_memory_stick_km* ms = buscar_ms(km, dir_actual);
        if(ms == NULL){
            log_error(km->logger, "No se encontró MS con esa direccion fisica");
            return false;
        }

        uint32_t direccion_local = dir_actual - ms->offset_global;
        uint32_t esp_restante_en_ms = ms->tamanio - direccion_local;
        uint32_t restante_escribir = tamanio - escrito;
        uint32_t escritura = (esp_restante_en_ms < restante_escribir) ? esp_restante_en_ms : restante_escribir;

        bool resultado = escribir_en_ms(km, ms, direccion_local, (char*)datos + escrito, escritura);

        if(!resultado){
            return false;
        }

        escrito += escritura;
    }
    
    return true;
}

bool escribir_en_ms (t_kernel_memory* km, t_memory_stick_km* ms, uint32_t direccion_local, void* datos, uint32_t tamanio){
    pthread_mutex_lock(&ms->mutex_ms);

    t_paquete* paquete = crear_paquete(MS_WRITE);
    agregar_a_paquete(paquete, &direccion_local, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(uint32_t));
    agregar_a_paquete(paquete, datos, tamanio);
    enviar_paquete(paquete, ms->socket_ms);
    eliminar_paquete(paquete);

    t_list* respuesta = recibir_paquete(ms->socket_ms);
    if(respuesta == NULL){
        pthread_mutex_unlock(&ms->mutex_ms);
        manejar_desconexion_ms(km, ms);
        return false;
    }
    int codOp = *(int*)list_get(respuesta, 0);

    list_destroy_and_destroy_elements(respuesta, free);

    if(codOp != RESPONSE_MS_WRITE_OK){
        pthread_mutex_unlock(&ms->mutex_ms);
        log_error(km->logger, "Se esperaba MS_RESPONSE_READ y llegó: %d", codOp);
        manejar_desconexion_ms(km, ms);
        //TODO considerar otros opCod o manejar la desconexion
        return false;
    }
    pthread_mutex_unlock(&ms->mutex_ms);

    return true;
}



void manejar_suspender_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    esperar_operacion_exclusiva(km);

    uint32_t pid = *(uint32_t*)list_get(paquete, 1);

    pthread_mutex_lock(&km->mutex_procesos);

    t_proceso_km* proceso = buscar_proceso(km, pid);
    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "PID %d no encontrado para suspender", pid);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return; 
    }

    while(list_size(proceso->tabla_segmentos) > 0){
        t_segmento_km* seg = list_remove(proceso->tabla_segmentos, 0);
        bool ok = mover_seg_a_swap(km, proceso, seg);
        if(!ok){
            pthread_mutex_unlock(&km->mutex_procesos);
            log_error(km->logger, "Error al mover segmento %d del PID %d a SWAP", seg->id_segmento, pid);
            t_paquete* error = crear_paquete(KM_ERROR);
            enviar_a_ks(km, error);
            return;
        }
    }
    pthread_mutex_unlock(&km->mutex_procesos);

    log_info(km->logger, "## PID: %d - Proceso suspendido", pid);
    t_paquete* ok = crear_paquete(KM_OK);
    enviar_a_ks(km, ok);

    notificar_memoria_disponible(km);
}

bool mover_seg_a_swap(t_kernel_memory* km, t_proceso_km* proceso, t_segmento_km* seg){
    uint32_t tamanio = seg->limite - seg->base;
    uint32_t base_fisica = seg->base;
    bool resultado = false;

    void* datos = leer_fisico(km, seg->base, tamanio);
    if(datos == NULL){
        log_error(km->logger, "Error al leer segmento %d de PID %d para mover a SWAP", seg->id_segmento, proceso->pid);
        return resultado;
    }

    int bloques_necesarios = (tamanio + km->swap->block_size - 1) / km->swap->block_size;

    pthread_mutex_lock(&km->swap->mutex_swap);

    int bloques_libres = calcular_bloques_libres(km);
    if(bloques_necesarios > bloques_libres){
        log_error(km->logger, "No hay suficientes bloques libres en SWAP para mover segmento %d de PID %d", seg->id_segmento, proceso->pid);
        pthread_mutex_unlock(&km->swap->mutex_swap);
        free(datos);
        return resultado;
    }

    for(int i = 0; i < bloques_necesarios; i++){
        int nro_bloque = -1;
        for(int j = 0; j < km->swap->blocks_count; j++){
            if(km->swap->bitmap[j] == false){
                nro_bloque = j;
                km->swap->bitmap[j]= true;
                break;
            }
        }
        
        uint32_t offset_en_datos = i * km->swap->block_size;
        uint32_t bytes_restantes = tamanio - offset_en_datos;
        uint32_t bytes_a_copiar = (bytes_restantes < (uint32_t)km->swap->block_size) 
                                   ? bytes_restantes : (uint32_t)km->swap->block_size;

        void* buffer_datos = calloc(1, km->swap->block_size);
        memcpy(buffer_datos, (char*)datos + offset_en_datos, bytes_a_copiar);

        bool ok = escribir_en_swap(km, nro_bloque, buffer_datos);
        free(buffer_datos);
        if(!ok){
            log_error(km->logger, "Error al escribir bloque %d en SWAP para segmento %d de PID %d", nro_bloque, seg->id_segmento, proceso->pid);
            pthread_mutex_unlock(&km->swap->mutex_swap);
            free(datos);
            return false;
        }

        t_bloque_swap* bloque = malloc(sizeof(t_bloque_swap));
        bloque->pid = proceso->pid;
        bloque->id_segmento = seg->id_segmento;
        bloque->nro_bloque = nro_bloque;
        bloque->tamanio_datos = bytes_a_copiar;
        list_add(km->swap->bloques_ocupados, bloque);
        resultado = true;
    }

    pthread_mutex_unlock(&km->swap->mutex_swap);
    free(datos);

    void* limpieza = calloc(1, tamanio);
    bool limpieza_ok = escribir_fisico(km, base_fisica, tamanio, limpieza);
    free(limpieza);
    if(!limpieza_ok){
        log_error(km->logger, "PID %d - Error al limpiar memoria física del segmento %d tras moverlo a SWAP", proceso->pid, seg->id_segmento);
    }

    log_info(km->logger, "## PID: %d - Segmento %d movido a SWAP (%d bloques)", proceso->pid, seg->id_segmento, bloques_necesarios);

    free(seg);

    return resultado;
}

bool escribir_en_swap(t_kernel_memory* km, int indice_bloque, void* datos){
    //pthread_mutex_lock(&km->swap->mutex_swap);

    t_paquete* paquete = crear_paquete(SWAP_WRITE);
    agregar_a_paquete(paquete, &indice_bloque, sizeof(int));
    agregar_a_paquete(paquete, datos, (size_t) km->swap->block_size);
    enviar_paquete(paquete, km->swap->socket_swap);
    eliminar_paquete(paquete);

    t_list* respuesta = recibir_paquete(km->swap->socket_swap);
    if(respuesta == NULL){
        pthread_mutex_unlock(&km->swap->mutex_swap);
        log_error(km->logger, "Error al recibir respuesta de SWAP_READ");
        return false;
    }

    int codOp = *(int*)list_get(respuesta, 0);
    if(codOp != SWAP_RESPONSE_WRITE_OK){
        pthread_mutex_unlock(&km->swap->mutex_swap);
        log_error(km->logger, "Se esperaba SWAP_RESPONSE_WRITE_OK y llegó: %d", codOp);
        list_destroy_and_destroy_elements(respuesta, free);
        return false;
    }

    list_destroy_and_destroy_elements(respuesta, free);
    //pthread_mutex_unlock(&km->swap->mutex_swap);

    return true;
}

void manejar_desuspender_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    esperar_operacion_exclusiva(km);

    uint32_t pid = *(uint32_t*)list_get(paquete, 1);

    pthread_mutex_lock(&km->mutex_procesos);

    t_proceso_km* proceso = buscar_proceso(km, pid);
    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "PID %d no encontrado para desuspender", pid);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return; 
    }

    t_list* ids_a_restaurar = obtener_ids_a_restaurar(km,pid);
    /*
    if(list_size(ids_a_restaurar) == 0){
        pthread_mutex_unlock(&km->mutex_procesos);
        list_destroy(ids_a_restaurar);
        log_error(km->logger, "PID %d no tiene segmentos en SWAP para desuspender", pid);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }
    */
    t_list* segs_reservados = list_create();
    bool hay_espacio = verificar_espacio(km, proceso, ids_a_restaurar, segs_reservados);

    if(!hay_espacio){
        pthread_mutex_unlock(&km->mutex_procesos);
        list_destroy_and_destroy_elements(ids_a_restaurar, free);
        list_destroy(segs_reservados);
        log_info(km->logger, "PID %d - No hay espacio para restaurar segmentos desde SWAP", pid);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }

    bool salio_bien = true;
    for (int i = 0; i < list_size(segs_reservados) && salio_bien; i++){
        t_segmento_km* seg = list_get(segs_reservados, i);
        salio_bien = mover_seg_desde_swap(km, proceso, seg);
    }
    
    pthread_mutex_unlock(&km->mutex_procesos);
    list_destroy_and_destroy_elements(ids_a_restaurar, free);
    list_destroy(segs_reservados);

    if(!salio_bien){
        log_error(km->logger, "Error al completar la restauración física de PID %d", pid);
        t_paquete* error = crear_paquete(KM_ERROR);
        enviar_a_ks(km, error);
        return;
    }

    log_info(km->logger, "## PID: %d - Proceso desuspendido", pid);
    t_paquete* ok = crear_paquete(KM_OK);
    enviar_a_ks(km, ok);
}

bool mover_seg_desde_swap(t_kernel_memory* km, t_proceso_km* proceso, t_segmento_km* segmento){
    uint32_t tamanio = segmento->limite - segmento->base;

    pthread_mutex_lock(&km->swap->mutex_swap);

    t_list* bloques_del_segmento = list_create();
    for(int i = 0; i < list_size(km->swap->bloques_ocupados); i++){
        t_bloque_swap* bloque = list_get(km->swap->bloques_ocupados, i);
        if(bloque->pid == proceso->pid && bloque->id_segmento == segmento->id_segmento){
            list_add(bloques_del_segmento, bloque);
        }
    }

    list_sort(bloques_del_segmento, comparar_por_nro_bloque);

    void* datos = malloc(tamanio);
    uint32_t offset = 0;
    bool error_lectura = false;

    for(int i = 0; i < list_size(bloques_del_segmento); i++){
        t_bloque_swap* bloque = list_get(bloques_del_segmento, i);
        void* leido = leer_de_swap(km, bloque->nro_bloque);
        if(leido == NULL){
            log_error(km->logger, "Error al leer bloque %d de SWAP (PID %d, segmento %d)", bloque->nro_bloque, proceso->pid, segmento->id_segmento);
            error_lectura = true;
            break;
        }
        memcpy((char*)datos + offset, leido, bloque->tamanio_datos);
        free(leido);
        offset += bloque->tamanio_datos;
    }

    pthread_mutex_unlock(&km->swap->mutex_swap);

    if(error_lectura){
        free(datos);
        list_destroy(bloques_del_segmento);
        return false;
    }

    bool escrito_ok = escribir_fisico(km, segmento->base, tamanio, datos);
    free(datos);

    if(!escrito_ok){
        log_error(km->logger, "Error al escribir físicamente segmento %d de PID %d restaurado", segmento->id_segmento, proceso->pid);
        list_destroy(bloques_del_segmento);
        return false;
    }

    pthread_mutex_lock(&km->swap->mutex_swap);

    for(int i = 0; i < list_size(bloques_del_segmento); i++){
        t_bloque_swap* bloque = list_get(bloques_del_segmento, i);
        km->swap->bitmap[bloque->nro_bloque] = false;
        for(int j = 0; j < list_size(km->swap->bloques_ocupados); j++){
            if(list_get(km->swap->bloques_ocupados, j) == bloque){
                list_remove_and_destroy_element(km->swap->bloques_ocupados, j, free);
                break;
            }
        }
    }
    pthread_mutex_unlock(&km->swap->mutex_swap);

    list_destroy(bloques_del_segmento);
    log_info(km->logger, "## PID: %d - Segmento %d restaurado desde SWAP", proceso->pid, segmento->id_segmento);
    return true;
}

bool verificar_espacio(t_kernel_memory* km, t_proceso_km* proceso, t_list* ids_a_restaurar, t_list* segs_reservados){
    for(int i =0; i<list_size(ids_a_restaurar); i++){
        int* ptr_id = list_get(ids_a_restaurar, i);
        int id_segmento = *ptr_id;
        uint32_t tamanio = calcular_tamanio_segmento(km, proceso->pid, id_segmento);

        t_hueco hueco = buscar_hueco(km, tamanio);

        if(hueco.resultado != HUECO_ENCONTRADO){
            log_error(km->logger, "PID %d - No hay espacio para restaurar segmento %d (tamanio %u)", proceso->pid, id_segmento, tamanio);
            deshacer_reserva(proceso, segs_reservados);
            return false;
        }

        t_segmento_km* seg_reservado = malloc(sizeof(t_segmento_km));
        seg_reservado->id_segmento = id_segmento;
        seg_reservado->base = hueco.base;
        seg_reservado->limite = hueco.base + tamanio;

        list_add(proceso->tabla_segmentos, seg_reservado);
        list_add(segs_reservados, seg_reservado);
    }

    return true;
}

void deshacer_reserva (t_proceso_km* proceso, t_list* segs_reservados){
    for(int i =0; i<list_size(segs_reservados) ; i++){
        t_segmento_km* seg = list_get(segs_reservados, i);
        for(int j =0; j<list_size(proceso->tabla_segmentos); j++){
            t_segmento_km* seg_proc = list_get(proceso->tabla_segmentos, j);
            if(seg_proc->id_segmento == seg->id_segmento){
                list_remove_and_destroy_element(proceso->tabla_segmentos, j, free);
                break;
            }
        }
    }
}

void* leer_de_swap (t_kernel_memory* km, int indice_bloque){
    //pthread_mutex_lock(&km->swap->mutex_swap);

    t_paquete* paquete = crear_paquete(SWAP_READ);
    agregar_a_paquete(paquete, &indice_bloque, sizeof(int));
    enviar_paquete(paquete, km->swap->socket_swap);
    eliminar_paquete(paquete);

    t_list* respuesta = recibir_paquete(km->swap->socket_swap);
    if(respuesta == NULL){
        //pthread_mutex_unlock(&km->swap->mutex_swap);
        log_error(km->logger, "Error al recibir respuesta de SWAP_READ");
        return NULL;
    }

    int codOp = *(int*)list_get(respuesta, 0);
    if(codOp != SWAP_RESPONSE_READ){
        //pthread_mutex_unlock(&km->swap->mutex_swap);
        log_error(km->logger, "Se esperaba SWAP_RESPONSE_READ y llegó: %d", codOp);
        list_destroy_and_destroy_elements(respuesta, free);
        return NULL;
    }

    void* datos = malloc(km->swap->block_size);
    memcpy(datos, list_get(respuesta, 1), km->swap->block_size);
    list_destroy_and_destroy_elements(respuesta, free);

    //pthread_mutex_unlock(&km->swap->mutex_swap);

    return datos;
}

uint32_t traducir_dir_logica(t_kernel_memory* km, t_proceso_km* proceso, uint32_t dir_logica, uint32_t tamanio){
    int id_segmento = dir_logica / km->segment_max_size;
    uint32_t desplazamiento = dir_logica % km->segment_max_size;
    uint32_t resultado = UINT32_MAX;

    for (int i = 0; i < list_size(proceso->tabla_segmentos); i++) {
        t_segmento_km* seg = list_get(proceso->tabla_segmentos, i);
        if (seg->id_segmento == id_segmento) {
            uint32_t tam_segmento = seg->limite - seg->base;
            if (desplazamiento + tamanio > tam_segmento) {
                resultado = UINT32_MAX; 
            } else{
                resultado = seg->base + desplazamiento;
            }
            break;
        }
    }

    return resultado; 
}

int calcular_bloques_libres(t_kernel_memory* km){
    int libres = 0;
    for (int i = 0; i < km->swap->blocks_count; i++) {
        if (km->swap->bitmap[i] == false) libres++;
    }
    return libres;
}

int calcular_bloques_necesarios_proceso(t_kernel_memory* km, t_proceso_km* proceso){
    uint32_t total_bytes = 0;
    for(int i = 0; i < list_size(proceso->tabla_segmentos); i++){
        t_segmento_km* seg = list_get(proceso->tabla_segmentos, i);
        total_bytes += (seg->limite - seg->base);
    }
    return (total_bytes + km->swap->block_size - 1) / km->swap->block_size;
}

t_list* obtener_ids_a_restaurar(t_kernel_memory* km, int pid){
    t_list* ids = list_create();

    pthread_mutex_lock(&km->swap->mutex_swap);
    for(int i = 0; i < list_size(km->swap->bloques_ocupados); i++){
        t_bloque_swap* bloque = list_get(km->swap->bloques_ocupados, i);
        if(bloque->pid != pid)continue;
        bool ya_esta = false;
        for(int j = 0; j < list_size(ids); j++){
            int id_seg = *(int*)list_get(ids, j);
            if(id_seg == bloque->id_segmento){
                ya_esta = true;
                break;
            }
        }

        if(!ya_esta){
            int* id_seg = malloc(sizeof(int));
            *id_seg = bloque->id_segmento;
            list_add(ids, id_seg);
        }
    }
    pthread_mutex_unlock(&km->swap->mutex_swap);
    return ids;
}

uint32_t calcular_tamanio_segmento(t_kernel_memory* km, int pid, int id_segmento){
    uint32_t total = 0;
    
    pthread_mutex_lock(&km->swap->mutex_swap);

    for(int i = 0; i < list_size(km->swap->bloques_ocupados); i++){
        t_bloque_swap* bloque = list_get(km->swap->bloques_ocupados, i);
        if(bloque->pid == pid && bloque->id_segmento == id_segmento){
            total += bloque->tamanio_datos;
        }
    }

    pthread_mutex_unlock(&km->swap->mutex_swap);

    return total;
}

bool comparar_por_nro_bloque(void* a, void* b){
    t_bloque_swap* bloque_a = (t_bloque_swap*) a;
    t_bloque_swap* bloque_b = (t_bloque_swap*) b;
    return bloque_a->nro_bloque < bloque_b->nro_bloque;
}
