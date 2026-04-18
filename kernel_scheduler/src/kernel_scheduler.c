#include "kernel_scheduler.h"

t_kernel_scheduler* inicializar_kernel_scheduler(int argc, char* argv[])
{
    t_kernel_scheduler* ks = malloc(sizeof(t_kernel_scheduler));


    ks->config         = config_create(argv[1]);
    ks->log_level      = config_get_string_value(ks->config, "LOG_LEVEL");
    ks->puerto_escucha = config_get_string_value(ks->config, "PUERTO_ESCUCHA");
    ks->logger         = log_create("kernel_scheduler.log", "KERNEL_SCHEDULER", true, logLevelFromString(ks->log_level));


    return ks;
}

void verificar_kernel_scheduler(t_kernel_scheduler* ks)
{
    log_info(ks->logger, "Kernel Scheduler Iniciado Correctamente");
    log_info(ks->logger, "Nivel de lof: %s", ks->log_level);
    log_info(ks->logger, "Puerto de Escucha: %s", ks->puerto_escucha);
}

void atender_conexiones(t_kernel_scheduler* ks)
{
    int socket_escucha = ks->socket; 

    while(1)
    {
        log_info(ks->logger, "Esperando Cliente...");
        int socket_cliente = esperar_cliente(socket_escucha);
        log_info(ks->logger, "Cliente conectado");

        while(1)
        {
            log_info(ks->logger, "Esperando paquete...");
            t_list* paquete = recibir_paquete(socket_cliente);

            if (paquete == NULL) {
                log_error(ks->logger, "El cliente se desconectó");
                close(socket_cliente);
                break; 
            }

            int codOp = *(int*)list_get(paquete, 0);

            switch(codOp)
            {
                case IO_HANDSHAKE: 
                    log_info(ks->logger, "El cliente se identifico como I/O");
                    t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
                    log_info(ks->logger, "Solicito que I/O se Desconecte");
                    eliminar_paquete(respuesta);
                    break;

                default:
                    log_info(ks->logger, "Código de Op: %d, no encontrado", codOp);
                    break;

            }
            list_destroy_and_destroy_elements(paquete, free);
        }
    }
}


