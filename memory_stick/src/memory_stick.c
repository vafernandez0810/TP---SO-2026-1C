#include "memory_stick.h"

t_memory_stick* inicializar_memory_stick(int argc, char* argv[]){
    t_memory_stick* ms = malloc (sizeof(t_memory_stick));

    ms->config               = config_create(argv[1]);
    ms->log_level            = config_get_string_value(ms->config, "LOG_LEVEL");
    ms->puerto_escucha       = config_get_string_value(ms->config, "PUERTO_ESCUCHA");
    ms->puerto_kernel_memory = config_get_string_value(ms->config, "PUERTO_KERNEL_MEMORY");
    ms->ip_kernel_memory     = config_get_string_value(ms->config, "IP_KERNEL_MEMORY");
    ms->logger               = log_create("memory_stick.log", "MEMORY_STICK", true, logLevelFromString(ms->log_level));
    ms->memory_delay         = config_get_int_value(ms->config, "MEMORY_DELAY");
    ms->tamanio          = (uint32_t) atoi(argv[2]);
    ms->memory               = malloc(ms->tamanio);
    ms->ip_ms = config_get_string_value(ms->config, "IP_MEMORY_STICK");

    //inicializa en 0
    memset(ms->memory, 0, ms->tamanio);
    return ms;
}


void verificar_memory_stick(t_memory_stick* ms)
{
    log_info(ms->logger, "Memory Stick Iniciado Correctamente");
    log_info(ms->logger, "Nivel de log: %s", ms->log_level);
    log_info(ms->logger, "Puerto de Escucha: %s", ms->puerto_escucha);
    log_info(ms->logger, "Puerto de Kernel Memory: %s", ms->puerto_kernel_memory);
    log_info(ms->logger, "IP Kernel Memory: %s", ms->ip_kernel_memory);
    log_info(ms->logger, "Memory Delay: %d ms", ms->memory_delay);
    log_info(ms->logger, "Memory Size: %u bytes", ms->tamanio);
}


void atender_conexiones(t_memory_stick* ms)
{
    int socket_escucha = ms->socket; 

    while(1){
        log_info(ms->logger, "Esperando Cliente...");
        int socket_cliente = esperar_cliente(socket_escucha);
        log_info(ms->logger, "Cliente conectado");

        t_atender_cliente_args* args = malloc(sizeof(t_atender_cliente_args));
        args->socket = socket_cliente;
        args->ms = ms;

        pthread_t hilo_id;
        int hid = pthread_create(&hilo_id, NULL, hilo_atender_cliente, args);

        if(hid!=0){
            log_error(ms->logger, "No se pudo crear el hilo para el cliente");
            free(args);
            close(socket_cliente);
            continue;
        }
        pthread_detach(hilo_id);
    }
}

void* hilo_atender_cliente (void* arg){
    t_atender_cliente_args* args = (t_atender_cliente_args*) arg;
    int socket_cliente = args->socket;
    t_memory_stick* ms = args-> ms;
    free(args);
    
    // Primero HANDSHAKE para identificar al cliente.
    log_info(ms->logger, "Esperando HANDSHAKE...");
    t_list* paquete = recibir_paquete(socket_cliente);

    if (paquete == NULL) {
        log_error(ms->logger, "El cliente se desconectó antes del handshake");
        close(socket_cliente);
        return NULL;
    }

    int codOp = *(int*)list_get(paquete, 0);

    switch(codOp)
    {
        case CPU_MS_HANDSHAKE:
            //int id_recibido = *(int*)list_get(paquete, 1);
            //list_destroy_and_destroy_elements(paquete, free);
            //log_info(ms->logger, "## CPU %d Conectada");
            atender_cpu(ms, socket_cliente);
            return NULL;

        default:
            log_info(ms->logger, "Handshake inválido/código desconocido: %d", codOp);
            close(socket_cliente);
            return NULL;
    }
}

void atender_cpu(t_memory_stick* ms, int socket_cliente){
    while (1) {
        t_list* paquete = recibir_paquete(socket_cliente);
        if (paquete == NULL) {
            log_error(ms->logger, "CPU se desconectó");
            close(socket_cliente);
            return;
        }

        int codOp = *(int*)list_get(paquete, 0);
        switch (codOp) {
            //TODO resolver CPU_ID
            //case CPU_ID:
                //int id_recibido = *(int*)list_get(paquete, 1);
                //log_info(ms->logger, "## CPU %d Conectada", id_recibido);
                //list_destroy_and_destroy_elements(paquete, free);
                //break;
            case MS_READ:
                log_info(ms->logger, "CPU quiere leer");
                manejar_read(ms, socket_cliente, paquete);
                break;
            case MS_WRITE:
                log_info(ms->logger, "CPU quiere escribir");
                manejar_write(ms, socket_cliente, paquete);
                break;
            default:
                log_info(ms->logger, "CPU opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}

void enviar_conexion(t_memory_stick* ms){
    int socket_kernel_memory = crear_conexion(ms->ip_kernel_memory, ms->puerto_kernel_memory);

    if(socket_kernel_memory == -1){
        log_error(ms->logger, "No se pudo conectar con Kernel Memory");
        return;
    }
    
    ms->socket_km = socket_kernel_memory;


    t_paquete* paquete = crear_paquete(MS_HANDSHAKE);  
    enviar_paquete(paquete, socket_kernel_memory);
    log_info(ms->logger, "Handshake enviado a Kernel Memory");
    eliminar_paquete(paquete);

    t_paquete* paqueteInfo = crear_paquete(MS_INFO);//MS_INFO (tamanio, ip, puerto)
    agregar_a_paquete(paqueteInfo, &(ms->tamanio), sizeof(uint32_t)); 
    agregar_a_paquete(paqueteInfo, ms->ip_ms, strlen(ms->ip_ms) + 1); 
    agregar_a_paquete(paqueteInfo, ms->puerto_escucha, strlen(ms->puerto_escucha) + 1); 
    enviar_paquete(paqueteInfo, socket_kernel_memory);
    log_info(ms->logger, "Info enviado a Kernel Memory");
    eliminar_paquete(paqueteInfo);

    t_atender_cliente_args* args = malloc(sizeof(t_atender_cliente_args));
    args->socket = socket_kernel_memory;
    args->ms = ms;

    pthread_t hilo_id;
    int hid = pthread_create(&hilo_id, NULL, hilo_atender_km, args);

    if(hid!=0){
        log_error(ms->logger, "No se pudo crear el hilo para el KM");
        free(args);
        close(socket_kernel_memory);
    }
    pthread_detach(hilo_id);

    log_info(ms->logger, "## Conectado a Kernel Memory");

}

void* hilo_atender_km(void* arg){
    t_atender_cliente_args* args = (t_atender_cliente_args*) arg;
    int socket_km = args->socket;
    t_memory_stick* ms = args-> ms;
    free(args);

    while (1) {
        t_list* paquete = recibir_paquete(socket_km);
        if (paquete == NULL) {
            log_error(ms->logger, "KM se desconectó");
            close(socket_km);
            return NULL;
        }

        int codOp = *(int*)list_get(paquete, 0);
        switch (codOp) {
            case MS_READ:
                log_debug(ms->logger, "KM quiere leer");
                manejar_read(ms, socket_km, paquete);
                break;
            case MS_WRITE:
                log_debug(ms->logger, "KM quiere escribir");
                manejar_write(ms, socket_km, paquete);
                break;
            default:
                log_info(ms->logger, "KM opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
    return NULL;
}

void manejar_read(t_memory_stick* ms, int socket_cliente, t_list* paquete){
    uint32_t direccion = *(uint32_t*) list_get(paquete, 1);
    uint32_t tamanio = *(uint32_t*) list_get(paquete, 2);

    usleep(ms->memory_delay * 1000); // Simula el delay de la memoria

    if(direccion + tamanio > ms->tamanio){
        log_error(ms->logger, "Lectura fuera de rango: dir=%u tam=%u tamanio de ms=%u", direccion, tamanio, ms->tamanio);
        return;//TODO considerar un codOp de error
    }

    void* dir_leidas = malloc(tamanio);
    memcpy(dir_leidas, ms->memory + direccion, tamanio);

    log_info(ms->logger, "## Lectura de %u bytes", tamanio);

    t_paquete* respuesta = crear_paquete(RESPONSE_MS_READ);
    agregar_a_paquete(respuesta, dir_leidas, tamanio);
    enviar_paquete(respuesta, socket_cliente);  
    eliminar_paquete(respuesta);
    free(dir_leidas);
}

void manejar_write(t_memory_stick* ms, int socket_cliente, t_list* paquete){
    uint32_t direccion = *(uint32_t*) list_get(paquete, 1);
    uint32_t tamanio = *(uint32_t*) list_get(paquete, 2);
    void* datos = list_get(paquete, 3);

    usleep(ms->memory_delay * 1000); // Simula el delay de la memoria

    if(direccion + tamanio > ms->tamanio){
        log_error(ms->logger, "Escritura fuera de rango: dir=%u tam=%u tamanio de ms=%u", direccion, tamanio, ms->tamanio);
        return;
    }//TODO considerar un codOp de error

    memcpy(ms->memory + direccion, datos, tamanio);

    log_info(ms->logger, "## Escritura de %u bytes", tamanio);

    t_paquete* respuesta = crear_paquete(RESPONSE_MS_WRITE_OK);
    enviar_paquete(respuesta, socket_cliente);  
    eliminar_paquete(respuesta);
}
