#include "kernel_memory.h"

t_kernel_memory* inicializar_kernel_memory(int argc, char* argv[])
{
    t_kernel_memory* km = malloc(sizeof(t_kernel_memory));


    km->config         = config_create(argv[1]);
    km->log_level      = config_get_string_value(km->config, "LOG_LEVEL");
    km->puerto_escucha = config_get_string_value(km->config, "PUERTO_ESCUCHA");
    km->logger         = log_create("kernel_memory.log", "KERNEL_MEMORY", true, logLevelFromString(km->log_level));
    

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
//Hilo por cliente, libera arg
//Espera el HANDSHAKE, segun el codOp llama al handler corespondiente
//Retorna NULL al terminar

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
            case KS_REQUEST:
                log_info(km->logger, "KS_REQUEST recibido");
                break;
            case KS_CREAR_PROCESO:
                manejar_crear_proceso(km, socket_cliente, paquete);
                log_info(km->logger, "KS_CREAR_PROCESO recibido");
                break;
            default:
                log_info(km->logger, "KS opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}

void manejar_crear_proceso(t_kernel_memory* km, int socket_cliente, t_list* paquete){
    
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


void atender_memory_stick(t_kernel_memory* km, int socket_cliente)
{
    //Falta incorporar el tamanio del MS
    log_info(km->logger, "## Memory Stick de <TAMAÑO> bytes Conectada");
    while (1) {
        t_list* paquete = recibir_paquete(socket_cliente);
        if (paquete == NULL) {
            log_error(km->logger, "Memory Stick se desconectó");
            close(socket_cliente);
            return;
        }

        int codOp = *(int*)list_get(paquete, 0);
        switch (codOp) {
            case MS_REQUEST:
                log_info(km->logger, "MS_REQUEST recibido");
                break;
            default:
                log_info(km->logger, "Memory Stick opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}

void atender_cpu(t_kernel_memory* km, int socket_cliente)
{
    //falta incorporar el ID del cpu
    log_info(km->logger, "## CPU <ID CPU> Conectada");
    while (1) {
        t_list* paquete = recibir_paquete(socket_cliente);
        if (paquete == NULL) {
            log_error(km->logger, "CPU se desconectó");
            close(socket_cliente);
            return;
        }

        int codOp = *(int*)list_get(paquete, 0);
        switch (codOp) {
            case CPU_KM_REQUEST:
                log_info(km->logger, "CPU_KM_REQUEST recibido");
                break;
            default:
                log_info(km->logger, "CPU opcode desconocido: %d", codOp);
                break;
        }
        list_destroy_and_destroy_elements(paquete, free);
    }
}