#include "memory_stick.h"

t_memory_stick* inicializar_memory_stick(int argc, char* argv[]){
    t_memory_stick* ms = malloc (sizeof(t_memory_stick));

    ms->config               = config_create(argv[1]);
    ms->log_level            = config_get_string_value(ms->config, "LOG_LEVEL");
    ms->puerto_escucha       = config_get_string_value(ms->config, "PUERTO_ESCUCHA");
    ms->puerto_kernel_memory = config_get_string_value(ms->config, "PUERTO_KERNEL_MEMORY");
    ms->ip_kernel_memory     = config_get_string_value(ms->config, "IP_KERNEL_MEMORY");
    ms->logger               = log_create("memory_stick.log", "MEMORY_STICK", true, logLevelFromString(ms->log_level));

    return ms;
}


void verificar_memory_stick(t_memory_stick* ms)
{
    log_info(ms->logger, "Memory Stick Iniciado Correctamente");
    log_info(ms->logger, "Nivel de log: %s", ms->log_level);
    log_info(ms->logger, "Puerto de Escucha: %s", ms->puerto_escucha);
    log_info(ms->logger, "Puerto de Kernel Memory: %s", ms->puerto_kernel_memory);
    log_info(ms->logger, "IP Kernel Memory: %s", ms->ip_kernel_memory);
}


void atender_conexiones(t_memory_stick* ms)
{
    int socket_escucha = ms->socket; 

    while(1)
    {
        log_info(ms->logger, "Esperando Cliente...");
        int socket_cliente = esperar_cliente(socket_escucha);
        log_info(ms->logger, "Cliente conectado");

        while(1)
        {
            log_info(ms->logger, "Esperando paquete...");
            t_list* paquete = recibir_paquete(socket_cliente);

            if (paquete == NULL) {
                log_error(ms->logger, "El cliente se desconectó");
                close(socket_cliente);
                break; 
            }

            int codOp = *(int*)list_get(paquete, 0);

            switch(codOp)
            {
                case CPU_MS_HANDSHAKE:
                {
                    log_info(ms->logger, "El cliente se identifico como CPU");
                    t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
                    log_info(ms->logger, "Solicito que CPU se Desconecte");
                    eliminar_paquete(respuesta);
                    break;
                }

                default:
                    log_info(ms->logger, "Código de Op: %d, no encontrado", codOp);
                    break;

            }
            list_destroy_and_destroy_elements(paquete, free);
        }
    }
}

void enviar_conexion(t_memory_stick* ms){
    int socket_kernel_memory = crear_conexion(ms->ip_kernel_memory, ms->puerto_kernel_memory);

    if(socket_kernel_memory == -1){
        log_error(ms->logger, "No se pudo conectar con Kernel Memory");
        return;
    }
    
    log_info(ms->logger, "Conexión establecida con Kernel Memory");

    t_paquete* paquete = crear_paquete(MS_HANDSHAKE);
    enviar_paquete(paquete, socket_kernel_memory);
    log_info(ms->logger, "Handshake enviado a Kernel Memory");
    eliminar_paquete(paquete);

    t_paquete* req_paquete = crear_paquete(MS_REQUEST);
    enviar_paquete(req_paquete, socket_kernel_memory);
    log_info(ms->logger, "MS_REQUEST enviado a Kernel Memory");
    eliminar_paquete(req_paquete);

    while (1)
    {
        log_info(ms->logger, "Esperando respuesta de Kernel Memory...");
        t_list* paquete_recibido = recibir_paquete(socket_kernel_memory);

        if(paquete_recibido == NULL){
            log_error(ms->logger, "Kernel Memory se desconectó");
            close(socket_kernel_memory);
            return;
        }

        int codOp= *(int*)list_get(paquete_recibido, 0);

        switch(codOp)
        {
            case PEDIDO_DESCONEXION:
                log_info(ms->logger, "Pedido de desconexion recibido de Kernel Memory");
                list_destroy_and_destroy_elements(paquete_recibido, free);
                return;

            default:
                log_info(ms->logger, "Código de Op desconocido de Kernel Memory: %d", codOp);
                list_destroy_and_destroy_elements(paquete_recibido, free);
                break;
        }
    }
    
}