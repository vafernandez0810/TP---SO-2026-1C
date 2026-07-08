#include "swap.h"

t_swap* inicializar_swap(int argc, char* argv[]){
    t_swap* swap = malloc(sizeof(t_swap));


    swap->config           = config_create(argv[1]);
    swap->log_level        = config_get_string_value(swap->config, "LOG_LEVEL");
    swap->ip_memory     = config_get_string_value(swap->config, "IP_KERNEL_MEMORY");
    swap->puerto_memory = config_get_string_value(swap->config, "PUERTO_KERNEL_MEMORY");
    swap->logger           = log_create("swap.log", "SWAP", true, logLevelFromString(swap->log_level));
    swap->swap_file_path = config_get_string_value(swap->config, "SWAP_FILE_PATH");
    swap->swap_file_size = config_get_int_value(swap->config, "SWAP_FILE_SIZE");
    swap->block_size = config_get_int_value(swap->config, "BLOCK_SIZE");

    swap->archivo = fopen(swap->swap_file_path, "wb+");
    if (swap->archivo == NULL) {
        log_error(swap->logger, "No se pudo abrir el archivo de swap: %s", swap->swap_file_path);
        exit(EXIT_FAILURE);
    }

    char* vacio = calloc(swap->swap_file_size, 1);
    fwrite(vacio, 1, swap->swap_file_size, swap->archivo);
    free(vacio);

    return swap;
}


void verificar_swap(t_swap* swap)
{
    log_info(swap->logger, "SWAP Iniciado correctamente");
    log_info(swap->logger, "Nivel de Log: %s", swap->log_level);
    log_info(swap->logger, "IP del Kernel Memory: %s", swap->ip_memory);
    log_info(swap->logger, "Puerto para Conectarse al Kernel Memory: %s", swap->puerto_memory);
    log_info(swap->logger, "Ruta del Archivo de SWAP: %s", swap->swap_file_path);
    log_info(swap->logger, "Tamaño del Archivo de SWAP: %d bytes", swap->swap_file_size);
    log_info(swap->logger, "Tamaño de Bloque: %d bytes", swap->block_size);
}

void enviar_conexion(t_swap* swap)
{
    int socket_memory = crear_conexion(swap->ip_memory, swap->puerto_memory);

    if (socket_memory == -1) {
        log_error(swap->logger, "No pude conectarme al KernelMemory");
        return;
    }
    t_paquete* paquete = crear_paquete(SWAP_HANDSHAKE);
    enviar_paquete(paquete, socket_memory);
    eliminar_paquete(paquete);
    log_info(swap->logger, "HANDSHAKE enviado");
    
    log_info(swap->logger, "## Conectado a Kernel Memory");

    t_paquete* tamanios = crear_paquete(SWAP_TAMANIOS);
    agregar_a_paquete(tamanios, &(swap->swap_file_size), sizeof(int));
    agregar_a_paquete(tamanios, &(swap->block_size), sizeof(int));
    enviar_paquete(tamanios, socket_memory);
    eliminar_paquete(tamanios);

    while(1)
    {
        //log_info(swap->logger, "Esperando Respuesta...");

        t_list* respuesta = recibir_paquete(socket_memory);

        if (respuesta == NULL) {
            log_error(swap->logger, "Se perdió la conexión con el Kernel Memory");
            break;
        }

        int codOp = *(int*)list_get(respuesta,0);

        switch(codOp)
        {
            case SWAP_READ:
                log_info(swap->logger, "Kernel Memory me pide leer");
                manejar_read(swap, socket_memory, respuesta);
                break;
            case SWAP_WRITE:
                log_info(swap->logger, "Kernel Memory me pide escribir");
                manejar_write(swap, socket_memory, respuesta);
                break;
            case PEDIDO_DESCONEXION:
                log_info(swap->logger, "Kernel Memory me pide desconectarme");
                return;
            default:
                log_info(swap->logger, "copOd desconocido: %d", codOp); 
                return;   
        }

        list_destroy_and_destroy_elements(respuesta, free);

    }

    liberar_conexion(socket_memory);

}

void manejar_read(t_swap* swap, int socket_cliente, t_list* paquete){
    uint32_t nro_bloque = *(uint32_t*) list_get(paquete, 1);

    log_info(swap->logger, "## Lectura del bloque: %u", nro_bloque);

    long offset =(long) nro_bloque * swap->block_size;
    fseek(swap->archivo, offset, SEEK_SET);

    void* buffer = malloc(swap->block_size);
    fread(buffer, 1, swap->block_size, swap->archivo);

    t_paquete* respuesta = crear_paquete(SWAP_RESPONSE_READ);
    agregar_a_paquete(respuesta, buffer, swap->block_size);
    enviar_paquete(respuesta, socket_cliente);
    eliminar_paquete(respuesta);
    free(buffer);
}

void manejar_write(t_swap* swap, int socket_cliente, t_list* paquete){
    uint32_t nro_bloque = *(uint32_t*) list_get(paquete, 1);
    void* datos = list_get(paquete, 2);

    log_info(swap->logger, "## Escritura del bloque: %u", nro_bloque);

    long offset =(long) nro_bloque * swap->block_size;
    fseek(swap->archivo, offset, SEEK_SET);
    fwrite(datos, 1, swap->block_size, swap->archivo);
    fflush(swap->archivo);

    t_paquete* respuesta = crear_paquete(SWAP_RESPONSE_WRITE_OK);
    enviar_paquete(respuesta, socket_cliente);
    eliminar_paquete(respuesta);
    free(datos);
}