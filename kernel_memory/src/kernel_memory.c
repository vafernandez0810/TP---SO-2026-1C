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
    km->procesos          = list_create();
    km->memory_sticks     = list_create();
    km->memoria_total = 0;
    pthread_mutex_init(&km->mutex_procesos, NULL);
    pthread_mutex_init(&km->mutex_memory_sticks, NULL);
    pthread_mutex_init(&km->mutex_compaction, NULL);
    pthread_cond_init(&km->cond_compaction_done, NULL);
    km->compaction_done = false;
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
            km->socket_ks = socket_cliente;
            atender_kernel_scheduler(km, socket_cliente);
            km->socket_ks = -1; // KS se desconectó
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
                manejar_crear_proceso(km, socket_cliente, paquete);
                break;

            case KM_FREE_SPACE_QUERY:
                manejar_free_space_query(km, socket_cliente, paquete);
                break;

            case KS_COMPACTION_OK:
                pthread_mutex_lock(&km->mutex_compaction);
                km->compaction_done = true;
                pthread_cond_signal(&km->cond_compaction_done);
                pthread_mutex_unlock(&km->mutex_compaction);
                break;

            case KS_FINALIZAR_PROCESO:
                manejar_finalizar_proceso(km, socket_cliente, paquete);
                break;

            default:
                log_info(km->logger, "KS opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}

void manejar_free_space_query(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    uint32_t espacio_libre = calcular_espacio_libre(km);
    t_paquete *resp = crear_paquete(KM_RESPONSE_FREE_SPACE);
    agregar_a_paquete(resp, &espacio_libre, sizeof(uint32_t));
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void manejar_crear_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int pid = *(int*) list_get(paquete,1);
    char* path = (char*) list_get(paquete,2);

    char* path_completo = string_from_format("%s/%s", km->scripts_basepath, path);
    
    char* contenido = leer_archivo(path_completo);
    free(path_completo);

    if (contenido == NULL){
        log_error(km->logger, "No se pudo abrir el archivo: %s", path);
        //considerar enviar un codOp por este error. Ej KM_ERROR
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
    proceso->segmentos = list_create();

    pthread_mutex_lock(&km->mutex_procesos);
    list_add(km->procesos, proceso);
    pthread_mutex_unlock(&km->mutex_procesos);

    log_info(km->logger, "## PID: %d - Proceso Creado",pid);

    t_paquete* respuesta = crear_paquete(KM_CONTEXT_OK);
    enviar_paquete(respuesta, socket_cliente);
    eliminar_paquete(respuesta);
    
}

void atender_swap(t_kernel_memory* km, int socket_cliente){
    log_info(km->logger, "## SWAP Conectado");

    while(1){
        t_list* paquete = recibir_paquete(socket_cliente);

        if (paquete == NULL) {
            log_error(km->logger, "SWAP se desconectó");
            close(socket_cliente);
            return;
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch(codOp)
        {
            case SWAP_REQUEST:
                log_info(km->logger, "SWAP_REQUEST recibido");
                break;

            default:
                log_info(km->logger, "SWAP opcode desconocido: %d", codOp);
                break;
        }

        list_destroy_and_destroy_elements(paquete, free);
    }
}

// KM inicia la comunicación con MS (envía MS_READ/MS_WRITE);
// la desconexión se detecta cuando esas operaciones fallan.
void atender_memory_stick(t_kernel_memory* km, int socket_cliente){
    t_list* paquete = recibir_paquete(socket_cliente);
    if (paquete == NULL) {
        log_error(km->logger, "MS se desconectó antes de enviar tamanio");
        close(socket_cliente);
        return;
    }
    int codOp = *(int*)list_get(paquete, 0);
    if (codOp != MS_SIZE) {
        log_error(km->logger, "Se esperaba MS_SIZE y llegó: %d", codOp);
        list_destroy_and_destroy_elements(paquete, free);
        close(socket_cliente);
        return;
    }

    uint32_t tamanio = *(uint32_t*) list_get(paquete, 1);
    list_destroy_and_destroy_elements(paquete, free);

    registrar_memory_stick(km, socket_cliente, tamanio);
    notificar_ks_mem_dispo(km);
    // este hilo termina; la desconexión se detecta en leer/escribir_bytes_fisico
}

t_memory_stick_km* registrar_memory_stick(t_kernel_memory* km, int socket_cliente, uint32_t tamanio){
    t_memory_stick_km* nuevo_ms = malloc(sizeof(t_memory_stick_km));
    nuevo_ms->socket_ms = socket_cliente;
    nuevo_ms->tamanio   = tamanio;
    pthread_mutex_init(&nuevo_ms->mutex_ms, NULL);

    pthread_mutex_lock(&km->mutex_memory_sticks);
    nuevo_ms->offset_global = km->memoria_total;
    list_add(km->memory_sticks, nuevo_ms);
    km->memoria_total += tamanio;
    pthread_mutex_unlock(&km->mutex_memory_sticks);

    log_info(km->logger, "## Memory Stick de %u bytes Conectada", tamanio);
    log_info(km->logger, "Memoria Total disponible: %u bytes", km->memoria_total);

    return nuevo_ms;
}

void atender_cpu(t_kernel_memory* km, int socket_cliente){
    // El ID de CPU se obtiene del handshake CPU_KM_HANDSHAKE que trae el id
    log_info(km->logger, "## CPU Conectada - socket %d", socket_cliente);
    while (1) {
        t_list* paquete = recibir_paquete(socket_cliente);
        if (paquete == NULL) {
            log_error(km->logger, "CPU se desconectó");
            close(socket_cliente);
            return;
        }

        int codOp = *(int*)list_get(paquete, 0);
        switch (codOp) {
            case KM_FETCH_INSTRUCTION:
                manejar_fetch_instruction(km, socket_cliente, paquete);
                break;
            case KM_GET_CONTEXTO:
                manejar_get_contexto(km, socket_cliente, paquete);
                break;
            case KM_SET_CONTEXTO:
                manejar_set_contexto(km, socket_cliente, paquete);
                break;
            case KM_READ_MEM:
                manejar_read_mem(km, socket_cliente, paquete);
                break;
            case KM_WRITE_MEM:
                manejar_write_mem(km, socket_cliente, paquete);
                break;
            case KM_MEM_ALLOC:
                manejar_mem_alloc(km, socket_cliente, paquete);
                break;
            case KM_MEM_FREE:
                manejar_mem_free(km, socket_cliente, paquete);
                break;
            default:
                log_info(km->logger, "CPU opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}

void manejar_fetch_instruction(t_kernel_memory*km, int socket_cliente, t_list* paquete){
    int pid_fetch = *(int*) list_get(paquete,1);
    uint32_t pc = *(uint32_t*) list_get(paquete,2);
    usleep(km->instruccion_delay * 1000);

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid_fetch);
    pthread_mutex_unlock(&km->mutex_procesos);

    if(proceso == NULL){
        log_error(km->logger, "Proceso con PID %d no encontrado en fetch", pid_fetch);
        //considerar enviar un codOp por este error. Ej KM_ERROR
        return;
    }

    if (pc >= proceso->cantidad_instrucciones) {
        log_error(km->logger, "PC %d fuera de rango para PID %d. Total: %d", pc, pid_fetch, proceso->cantidad_instrucciones);
        //considerar enviar un codOp por este error. Ej KM_ERROR
        return;
    }

    char* instruccion = proceso->instrucciones[pc];

    log_info(km->logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s", pid_fetch, pc, instruccion);

    t_paquete* respuesta = crear_paquete(KM_RESPONSE_INTRUCTION);
    agregar_a_paquete(respuesta, instruccion, strlen(instruccion) + 1);
    enviar_paquete(respuesta, socket_cliente);
    eliminar_paquete(respuesta);

}

void manejar_get_contexto(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int pid = *(int*) list_get(paquete,1);
    
    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid);
    pthread_mutex_unlock(&km->mutex_procesos);

    if(proceso == NULL){
        log_error(km->logger, "Proceso con PID %d no encontrado", pid);
        //considerar enviar un codOp por este error. Ej KM_ERROR
        return;
    }

    t_contexto* contexto = proceso->contexto;

    log_info(km->logger, "## PID: %d - Contexto de ejecucion: PC: %d - AX: %d - BX: %d - CX: %d - DX: %d - EAX: %d - EBX: %d - ECX: %d - EDX: %d - SI: %d - DI: %d",
             pid, contexto->pc, contexto->ax, contexto->bx, contexto->cx, contexto->dx, contexto->eax, contexto->ebx, contexto->ecx, contexto->edx, contexto->si, contexto->di);
    
    t_buffer* buffer = serializar_contexto(contexto);
    t_paquete* respuesta = crear_paquete(KM_RESPONSE_CONTEXTO);
    agregar_a_paquete(respuesta, buffer->stream, buffer->size);
    enviar_paquete(respuesta, socket_cliente);
    liberar_buffer_contexto(buffer);
    eliminar_paquete(respuesta);

    log_info(km->logger, "## Contexto de PID %d enviado", pid);

}

void manejar_set_contexto(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int pid = *(int*) list_get(paquete,1);
    void* streamDatos = list_get(paquete, 2);

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid);
    if(proceso == NULL){
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "Proceso con PID %d no encontrado", pid);
        //considerar enviar un codOp por este error. Ej KM_ERROR
        return;
    }

    free(proceso->contexto); //libera el contexto anterior
    proceso->contexto = deserializar_contexto(streamDatos); //nuevo contexto q hace un nuevo malloc
    log_info(km->logger, "## PID: %d - Contexto de ejecucion: PC: %d - AX: %d - BX: %d - CX: %d - DX: %d - EAX: %d - EBX: %d - ECX: %d - EDX: %d - SI: %d - DI: %d",
            pid, proceso->contexto->pc, proceso->contexto->ax, proceso->contexto->bx, proceso->contexto->cx, proceso->contexto->dx, proceso->contexto->eax, proceso->contexto->ebx, proceso->contexto->ecx, proceso->contexto->edx, proceso->contexto->si, proceso->contexto->di);
    
    pthread_mutex_unlock(&km->mutex_procesos);

    t_paquete* respuesta = crear_paquete(KM_OK);//considerar usar un copOp de error, hablar con marcus
    enviar_paquete(respuesta, socket_cliente);
    eliminar_paquete(respuesta);
}

void manejar_read_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int      pid       = *(int*)     list_get(paquete, 1);
    uint32_t dir_logica = *(uint32_t*)list_get(paquete, 2);
    uint32_t tamanio   = sizeof(uint32_t); // MOV_IN lee un uint32_t

    int64_t dir_fisica = traducir_dir_logica(km, pid, dir_logica, tamanio);

    if (dir_fisica < 0) {
        log_error(km->logger, "## PID: %d - SEG_FAULT en lectura dir_logica=%u", pid, dir_logica);
        t_paquete* resp = crear_paquete(KM_MEM_ERROR);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    log_info(km->logger, "## PID: %d - Lectura - Dir. Fisica: %u - Tamanio: %u",
             pid, (uint32_t)dir_fisica, tamanio);

    uint32_t valor = 0;
    if (!leer_bytes_fisico(km, (uint32_t)dir_fisica, &valor, tamanio)) {
        t_paquete* resp = crear_paquete(KM_MEM_ERROR);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    t_paquete* resp = crear_paquete(KM_RESPONSE_READ);
    agregar_a_paquete(resp, &valor, sizeof(uint32_t));
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

void manejar_write_mem(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    int      pid        = *(int*)     list_get(paquete, 1);
    uint32_t dir_logica = *(uint32_t*)list_get(paquete, 2);
    uint32_t valor      = *(uint32_t*)list_get(paquete, 3);
    uint32_t tamanio    = sizeof(uint32_t); // MOV_OUT escribe un uint32_t

    int64_t dir_fisica = traducir_dir_logica(km, pid, dir_logica, tamanio);

    if (dir_fisica < 0) {
        log_error(km->logger, "## PID: %d - SEG_FAULT en escritura dir_logica=%u", pid, dir_logica);
        // CPU no espera respuesta para KM_WRITE_MEM
        return;
    }

    log_info(km->logger, "## PID: %d - Escritura - Dir. Fisica: %u - Tamanio: %u",
             pid, (uint32_t)dir_fisica, tamanio);

    escribir_bytes_fisico(km, (uint32_t)dir_fisica, &valor, tamanio);
    // CPU (op_mov_out) no espera respuesta, no enviar nada
}

// Libera espacio ocupado por segmentos del proceso, y luego elimina el proceso de la lista.
uint32_t calcular_espacio_libre(t_kernel_memory* km) {
    uint32_t usado = 0;

    pthread_mutex_lock(&km->mutex_procesos);
    for (int i = 0; i < list_size(km->procesos); i++) {
        t_proceso_km* proc = list_get(km->procesos, i);
        for (int j = 0; j < list_size(proc->segmentos); j++) {
            t_segmento* seg = list_get(proc->segmentos, j);
            usado += seg->limite;
        }
    }
    pthread_mutex_unlock(&km->mutex_procesos);

    pthread_mutex_lock(&km->mutex_memory_sticks);
    uint32_t total = km->memoria_total;
    pthread_mutex_unlock(&km->mutex_memory_sticks);

    return (total > usado) ? (total - usado) : 0;
}
//Función de comparación para ordenar segmentos por dirección base (de menor a mayor).
static bool segmento_menor_base(void* a, void* b) {
    return ((t_segmento*)a)->base < ((t_segmento*)b)->base;
}

//Retorna la dirección física de inicio del mejor hueco, o -1 si no hay.
int32_t encontrar_hueco(t_kernel_memory* km, uint32_t tamanio) {
    t_list* todos = list_create();

    pthread_mutex_lock(&km->mutex_procesos);
    for (int i = 0; i < list_size(km->procesos); i++) {
        t_proceso_km* proc = list_get(km->procesos, i);
        for (int j = 0; j < list_size(proc->segmentos); j++) {
            list_add(todos, list_get(proc->segmentos, j));
        }
    }
    pthread_mutex_unlock(&km->mutex_procesos);

    list_sort(todos, segmento_menor_base);

    pthread_mutex_lock(&km->mutex_memory_sticks);
    uint32_t mem_total = km->memoria_total;
    pthread_mutex_unlock(&km->mutex_memory_sticks);

    bool best_fit = (strcmp(km->allocation_strategy, "BEST") == 0);
    int32_t  mejor_base  = -1;
    uint32_t mejor_size  = best_fit ? UINT32_MAX : 0;

    uint32_t cursor = 0;
    int n = list_size(todos);

    for (int i = 0; i <= n; i++) {
        uint32_t hole_start = cursor;
        uint32_t hole_end;

        if (i < n) {
            t_segmento* seg = list_get(todos, i);
            hole_end = seg->base;
            cursor   = seg->base + seg->limite;
        } else {
            hole_end = mem_total;
        }

        if (hole_end <= hole_start) continue;
        uint32_t hole_size = hole_end - hole_start;

        if (hole_size >= tamanio) {
            if (best_fit) {
                if (hole_size < mejor_size) {
                    mejor_size = hole_size;
                    mejor_base = (int32_t)hole_start;
                }
            } else { // WORST FIT
                if (hole_size > mejor_size) {
                    mejor_size = hole_size;
                    mejor_base = (int32_t)hole_start;
                }
            }
        }
    }

    list_destroy(todos); // solo destruye la lista, no los elementos (son punteros compartidos)
    return mejor_base;
}

//Traduccion de memoria logica a fisica: devuelve la dir fisica o -1 si hay error (SEG_FAULT)
int64_t traducir_dir_logica(t_kernel_memory* km, int pid, uint32_t dir_logica, uint32_t tamanio) {
    uint32_t num_segmento   = dir_logica / (uint32_t)km->segment_max_size;
    uint32_t desplazamiento = dir_logica % (uint32_t)km->segment_max_size;

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid);
    if (!proceso) {
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "## PID: %d no encontrado en traduccion", pid);
        return -1;
    }

    t_segmento* seg = NULL;
    for (int i = 0; i < list_size(proceso->segmentos); i++) {
        t_segmento* s = list_get(proceso->segmentos, i);
        if (s->id == num_segmento) { seg = s; break; }
    }

    if (!seg) {
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "## PID: %d - Segmento %u no existe (SEG_FAULT)", pid, num_segmento);
        return -1;
    }

    if (desplazamiento + tamanio > seg->limite) {
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "## PID: %d - Acceso fuera del segmento %u (SEG_FAULT)", pid, num_segmento);
        return -1;
    }

    uint32_t dir_fisica = seg->base + desplazamiento;
    pthread_mutex_unlock(&km->mutex_procesos);
    return (int64_t)dir_fisica;
}

//Maneja la desconexión de un Memory Stick: lo elimina de la lista, libera recursos y notifica al KS.
void manejar_ms_desconexion(t_kernel_memory* km, t_memory_stick_km* ms_fail) {
    pthread_mutex_lock(&km->mutex_memory_sticks);
    bool encontrado = false;
    for (int i = 0; i < list_size(km->memory_sticks); i++) {
        if (list_get(km->memory_sticks, i) == ms_fail) {
            list_remove(km->memory_sticks, i);
            km->memoria_total -= ms_fail->tamanio;
            encontrado = true;
            break;
        }
    }
    pthread_mutex_unlock(&km->mutex_memory_sticks);

    if (!encontrado) return; // ya fue manejado por otro hilo

    log_error(km->logger, "Memory Stick (offset=%u) desconectada - Blue Screen of Death inminente",
              ms_fail->offset_global);

    pthread_mutex_destroy(&ms_fail->mutex_ms);
    close(ms_fail->socket_ms);
    free(ms_fail);

    notificar_ks_blue_screen(km);
}
//Lee o escribe en memoria física, manejando la lógica de dividir la operación si cruza límites de Memory Stick,
bool leer_bytes_fisico(t_kernel_memory* km, uint32_t dir_fisica, void* buffer, uint32_t tamanio) {
    uint32_t leidos = 0;

    while (leidos < tamanio) {
        t_memory_stick_km* ms_actual = NULL;

        pthread_mutex_lock(&km->mutex_memory_sticks);
        for (int i = 0; i < list_size(km->memory_sticks); i++) {
            t_memory_stick_km* ms = list_get(km->memory_sticks, i);
            uint32_t cur = dir_fisica + leidos;
            if (cur >= ms->offset_global && cur < ms->offset_global + ms->tamanio) {
                ms_actual = ms;
                break;
            }
        }
        pthread_mutex_unlock(&km->mutex_memory_sticks);

        if (!ms_actual) {
            log_error(km->logger, "No se encontro MS para dir_fisica=%u", dir_fisica + leidos);
            return false;
        }

        uint32_t local_addr    = (dir_fisica + leidos) - ms_actual->offset_global;
        uint32_t bytes_en_ms   = ms_actual->tamanio - local_addr;
        uint32_t bytes_a_leer  = (tamanio - leidos < bytes_en_ms) ? (tamanio - leidos) : bytes_en_ms;

        pthread_mutex_lock(&ms_actual->mutex_ms);
        t_paquete* p = crear_paquete(MS_READ);
        agregar_a_paquete(p, &local_addr,   sizeof(uint32_t));
        agregar_a_paquete(p, &bytes_a_leer, sizeof(uint32_t));
        enviar_paquete(p, ms_actual->socket_ms);
        eliminar_paquete(p);

        t_list* resp = recibir_paquete(ms_actual->socket_ms);
        bool ok = false;
        if (resp) {
            int cod = *(int*)list_get(resp, 0);
            if (cod == RESPONSE_MS_READ) {
                void* datos = list_get(resp, 1);
                memcpy((char*)buffer + leidos, datos, bytes_a_leer);
                ok = true;
            }
            list_destroy_and_destroy_elements(resp, free);
        }
        pthread_mutex_unlock(&ms_actual->mutex_ms);

        if (!ok) {
            manejar_ms_desconexion(km, ms_actual);
            return false;
        }
        leidos += bytes_a_leer;
    }
    return true;
}
//Lee o escribe en memoria física, manejando la lógica de dividir la operación si cruza límites de Memory Stick, 
//y maneja errores/desconexiones.
bool escribir_bytes_fisico(t_kernel_memory* km, uint32_t dir_fisica, void* buffer, uint32_t tamanio) {
    uint32_t escritos = 0;

    while (escritos < tamanio) {
        t_memory_stick_km* ms_actual = NULL;

        pthread_mutex_lock(&km->mutex_memory_sticks);
        for (int i = 0; i < list_size(km->memory_sticks); i++) {
            t_memory_stick_km* ms = list_get(km->memory_sticks, i);
            uint32_t cur = dir_fisica + escritos;
            if (cur >= ms->offset_global && cur < ms->offset_global + ms->tamanio) {
                ms_actual = ms;
                break;
            }
        }
        pthread_mutex_unlock(&km->mutex_memory_sticks);

        if (!ms_actual) {
            log_error(km->logger, "No se encontro MS para escritura dir_fisica=%u", dir_fisica + escritos);
            return false;
        }

        uint32_t local_addr      = (dir_fisica + escritos) - ms_actual->offset_global;
        uint32_t bytes_en_ms     = ms_actual->tamanio - local_addr;
        uint32_t bytes_a_escribir = (tamanio - escritos < bytes_en_ms) ? (tamanio - escritos) : bytes_en_ms;

        pthread_mutex_lock(&ms_actual->mutex_ms);
        t_paquete* p = crear_paquete(MS_WRITE);
        agregar_a_paquete(p, &local_addr,       sizeof(uint32_t));
        agregar_a_paquete(p, &bytes_a_escribir, sizeof(uint32_t));
        agregar_a_paquete(p, (char*)buffer + escritos, bytes_a_escribir);
        enviar_paquete(p, ms_actual->socket_ms);
        eliminar_paquete(p);

        t_list* resp = recibir_paquete(ms_actual->socket_ms);
        bool ok = false;
        if (resp) {
            int cod = *(int*)list_get(resp, 0);
            ok = (cod == RESPONSE_MS_WRITE_OK);
            list_destroy_and_destroy_elements(resp, free);
        }
        pthread_mutex_unlock(&ms_actual->mutex_ms);

        if (!ok) {
            manejar_ms_desconexion(km, ms_actual);
            return false;
        }
        escritos += bytes_a_escribir;
    }
    return true;
}

//Maneja la solicitud de MEM_ALLOC: encuentra un hueco, asigna el segmento al proceso, y responde al CPU. 
//Si no hay espacio, responde error.
void manejar_mem_alloc(t_kernel_memory* km, int socket_cliente, t_list* paquete) {
    int      pid         = *(int*)     list_get(paquete, 1);
    uint32_t id_segmento = *(uint32_t*)list_get(paquete, 2);
    uint32_t tamanio     = *(uint32_t*)list_get(paquete, 3);

    if (tamanio > (uint32_t)km->segment_max_size) {
        log_error(km->logger, "## PID: %d - MEM_ALLOC: tamanio %u > SEGMENT_MAX_SIZE %d",
                  pid, tamanio, km->segment_max_size);
        t_paquete* resp = crear_paquete(KM_MEM_ERROR);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    int32_t base = encontrar_hueco(km, tamanio);

    if (base < 0) {
        uint32_t libre = calcular_espacio_libre(km);
        if (libre >= tamanio) {
            // Hay espacio pero fragmentado: solicitar compactación
            solicitar_compactacion(km);
            base = encontrar_hueco(km, tamanio);
        }
    }

    if (base < 0) {
        log_error(km->logger, "## PID: %d - Sin espacio para segmento %u (tam=%u)",
                  pid, id_segmento, tamanio);
        t_paquete* resp = crear_paquete(KM_MEM_ERROR);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    t_segmento* seg = malloc(sizeof(t_segmento));
    seg->id     = id_segmento;
    seg->base   = (uint32_t)base;
    seg->limite = tamanio;

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid);
    if (!proceso) {
        pthread_mutex_unlock(&km->mutex_procesos);
        free(seg);
        log_error(km->logger, "## PID: %d no encontrado en MEM_ALLOC", pid);
        t_paquete* resp = crear_paquete(KM_MEM_ERROR);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }
    list_add(proceso->segmentos, seg);
    pthread_mutex_unlock(&km->mutex_procesos);

    log_info(km->logger, "## PID: %d - Segmento Creado %u - Tamaño: %u",
             pid, id_segmento, tamanio);

    t_paquete* resp = crear_paquete(KM_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}
//Maneja la solicitud de MEM_FREE: libera el segmento del proceso. 
void manejar_mem_free(t_kernel_memory* km, int socket_cliente, t_list* paquete) {
    int      pid         = *(int*)     list_get(paquete, 1);
    uint32_t id_segmento = *(uint32_t*)list_get(paquete, 2);

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = buscar_proceso(km, pid);
    if (!proceso) {
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "## PID: %d no encontrado en MEM_FREE", pid);
        t_paquete* resp = crear_paquete(KM_MEM_ERROR);
        enviar_paquete(resp, socket_cliente);
        eliminar_paquete(resp);
        return;
    }

    for (int i = 0; i < list_size(proceso->segmentos); i++) {
        t_segmento* seg = list_get(proceso->segmentos, i);
        if (seg->id == id_segmento) {
            list_remove(proceso->segmentos, i);
            log_info(km->logger, "## PID: %d - Segmento %u liberado", pid, id_segmento);
            free(seg);
            break;
        }
    }
    pthread_mutex_unlock(&km->mutex_procesos);

    t_paquete* resp = crear_paquete(KM_OK);
    enviar_paquete(resp, socket_cliente);
    eliminar_paquete(resp);
}

//Función de compactación: mueve los segmentos para eliminar fragmentación, actualizando sus direcciones base.
void compactar_memoria(t_kernel_memory* km) {
    // Recolectar todos los segmentos de todos los procesos
    t_list* todos = list_create();

    pthread_mutex_lock(&km->mutex_procesos);
    for (int i = 0; i < list_size(km->procesos); i++) {
        t_proceso_km* proc = list_get(km->procesos, i);
        for (int j = 0; j < list_size(proc->segmentos); j++) {
            list_add(todos, list_get(proc->segmentos, j));
        }
    }
    pthread_mutex_unlock(&km->mutex_procesos);

    // Ordenar por dirección física base
    list_sort(todos, segmento_menor_base);

    uint32_t cursor = 0;
    for (int i = 0; i < list_size(todos); i++) {
        t_segmento* seg = list_get(todos, i);
        if (seg->base != cursor) {
            void* buf = malloc(seg->limite);
            leer_bytes_fisico(km,  seg->base, buf, seg->limite);
            escribir_bytes_fisico(km, cursor,    buf, seg->limite);
            free(buf);
            seg->base = cursor;
        }
        cursor += seg->limite;
    }

    list_destroy(todos);
    log_info(km->logger, "Compactación completada. Bytes usados: %u", cursor);
}
//Solicita al KS que desaloje las CPUs para realizar la compactación, 
//espera confirmación, ejecuta la compactación, y luego notifica al KS que terminó.
void solicitar_compactacion(t_kernel_memory* km) {
    if (km->socket_ks < 0) {
          compactar_memoria(km);
        return;
    }

    // Pedir a KS que desaloje todas las CPUs
    t_paquete* p = crear_paquete(KM_NEED_COMPACTION);
    enviar_paquete(p, km->socket_ks);
    eliminar_paquete(p);

    // Esperar confirmación de que todas las CPUs fueron desalojadas
    pthread_mutex_lock(&km->mutex_compaction);
    km->compaction_done = false;
    while (!km->compaction_done)
        pthread_cond_wait(&km->cond_compaction_done, &km->mutex_compaction);
    pthread_mutex_unlock(&km->mutex_compaction);

    // Delay de compactación configurado
    usleep(km->compaction_delay * 1000);

    compactar_memoria(km);

    // Notificar al KS que terminó la compactación
    t_paquete* p2 = crear_paquete(KM_COMPACTION_DONE);
    enviar_paquete(p2, km->socket_ks);
    eliminar_paquete(p2);
}

//Maneja la solicitud de finalizar proceso: libera todos sus segmentos, instrucciones, contexto, 
//y elimina el proceso de la lista.
void manejar_finalizar_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete) {
    int pid = *(int*) list_get(paquete, 1);

    pthread_mutex_lock(&km->mutex_procesos);
    t_proceso_km* proceso = NULL;
    int idx = -1;
    for (int i = 0; i < list_size(km->procesos); i++) {
        t_proceso_km* p = list_get(km->procesos, i);
        if (p->pid == pid) { proceso = p; idx = i; break; }
    }

    if (!proceso) {
        pthread_mutex_unlock(&km->mutex_procesos);
        log_error(km->logger, "## PID: %d - KS_FINALIZAR_PROCESO: proceso no encontrado", pid);
        return;
    }

    list_remove(km->procesos, idx);
    pthread_mutex_unlock(&km->mutex_procesos);

    list_destroy_and_destroy_elements(proceso->segmentos, free);

    for (int i = 0; i < proceso->cantidad_instrucciones; i++)
        free(proceso->instrucciones[i]);
    free(proceso->instrucciones);

    free(proceso->contexto);
    free(proceso);

    log_info(km->logger, "## PID: %d - Proceso finalizado y memoria liberada", pid);
}

//Notifica al KS que hay memoria disponible (después de una desconexión de MS o liberación de segmento).
void notificar_ks_mem_dispo(t_kernel_memory* km) {
    if (km->socket_ks < 0) return;
    t_paquete* p = crear_paquete(KM_MEM_DISPO);
    enviar_paquete(p, km->socket_ks);
    eliminar_paquete(p);
}
//Notifica al KS que ocurrió un error crítico (desconexión de MS durante operación, o falta de espacio), 
//para que tome acciones (ej. desalojar CPUs, finalizar procesos, etc.).
void notificar_ks_blue_screen(t_kernel_memory* km) {
    if (km->socket_ks < 0) return;
    t_paquete* p = crear_paquete(KM_BSOD);
    enviar_paquete(p, km->socket_ks);
    eliminar_paquete(p);
}
