#include "swap.h"

t_swap* inicializar_swap(int argc, char* argv[]){
    t_swap* swap = malloc(sizeof(t_swap));


    swap->config           = config_create(argv[1]);
    swap->log_level        = config_get_string_value(swap->config, "LOG_LEVEL");
    swap->ip_memory     = config_get_string_value(swap->config, "IP_KERNEL_MEMORY");
    swap->puerto_memory = config_get_string_value(swap->config, "PUERTO_KERNEL_MEMORY");
    swap->logger           = log_create("swap.log", "SWAP", true, logLevelFromString(swap->log_level));

    return swap;
}


void verificar_swap(t_swap* swap)
{
    log_info(swap->logger, "SWAP Iniciado correctamente");
    log_info(swap->logger, "Nivel de Log: %s", swap->log_level);
    log_info(swap->logger, "IP del Kernel Memory: %s", swap->ip_memory);
    log_info(swap->logger, "Puerto para Conectarse al Kernel Memory: %s", swap->puerto_memory);
}

void enviar_conexion(t_swap* swap)
{
    int socket_memory = crear_conexion(swap->ip_memory, swap->puerto_memory);

    if (socket_memory == -1) {
        log_error(swap->logger, "No pude conectarme al KernelMemory");
        return;
    }

    log_info(swap->logger, "Conexion Establecida con Kernel KernelMemory");

    t_paquete* paquete = crear_paquete(SWAP_HANDSHAKE);
    enviar_paquete(paquete, socket_memory);
    eliminar_paquete(paquete);
    log_info(swap->logger, "HNDSHAKE enviado");

    while(1)
    {
        log_info(swap->logger, "Esperando Respuesta...");

        t_list* respuesta = recibir_paquete(socket_memory);

        if (respuesta == NULL) {
            log_error(swap->logger, "Se perdió la conexión con el Kernel Memory");
            break;
        }

        int codOp = *(int*)list_get(respuesta,0);

        switch(codOp)
        {
            case PEDIDO_DESCONEXION:

                log_info(swap->logger, "Kernel Memory me pide desconectarme");
                return;

            default:
                log_info(swap->logger, "A %d no lo conozco", codOp); 
                return;   
        }

        list_destroy_and_destroy_elements(respuesta, free);

    }

    liberar_conexion(socket_memory);

}