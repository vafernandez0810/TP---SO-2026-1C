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

void atender_conexiones(t_kernel_scheduler* ks)
{
    int socket_escucha = ks->socket; 

    while(1)
    {
        log_info(ks->logger, "Esperando Cliente");
        int socket_cliente = esperar_cliente(socket_escucha);
        log_info(ks->logger, "Cliente conectado");

        while(1)
        {
            t_list* paquete = recibir_paquete(socket_cliente);

            if (paquete == NULL) {
                log_error(ks->logger, "El cliente se desconectó");
                close(socket_cliente); // No te olvides de cerrar el del cliente
                break; 
            }

            int codOp = *(int*)list_get(paquete, 0);

            switch(codOp)
            {
                case IO_HANDSHAKE: 
                    log_info(ks->logger, "El cliente se identifico como I/O");
                    t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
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


