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
    log_info(km->logger, "Kernel Scheduler Iniciado Correctamente");
    log_info(km->logger, "Nivel de log: %s", km->log_level);
    log_info(km->logger, "Puerto de Escucha: %s", km->puerto_escucha);
}

void atender_conexiones(t_kernel_memory* km)
{

    int socket_escucha = km->socket; 

    while(1)
    {
        log_info(km->logger, "Esperando Cliente...");
        int socket_cliente = esperar_cliente(socket_escucha);
        log_info(km->logger, "Cliente conectado");

        while(1)
        {
            log_info(km->logger, "Esperando paquete...");
            t_list* paquete = recibir_paquete(socket_cliente);

            if (paquete == NULL) {
                log_error(km->logger, "El cliente se desconectó");
                close(socket_cliente);
                break; 
            }

            int codOp = *(int*)list_get(paquete, 0);

            switch(codOp)
            {
                case KS_HANDSHAKE:
                {
                    log_info(km->logger, "El cliente se identifico como Kernel Scheduler");
                    t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
                    log_info(km->logger, "Solicito que Kernel Scheduler se Desconecte");
                    eliminar_paquete(respuesta);
                    break;
                }
                
                case SWAP_HANDSHAKE:
                {
                    log_info(km->logger, "El cliente se identifico como SWAP");
                    t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
                    log_info(km->logger, "Solicito que SWAP se Desconecte");
                    eliminar_paquete(respuesta);
                    break;
                }
                
                case MS_HANDSHAKE: 
                {
                    log_info(km->logger, "El cliente se identifico como Memory Stick");
                    t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
                    log_info(km->logger, "Solicito que Memory Stick se Desconecte");
                    eliminar_paquete(respuesta);
                    break;
                }
                
                case CPU_KM_HANDSHAKE: 
                {
                    log_info(km->logger, "El cliente se identifico como CPU");
                    t_paquete* respuesta = crear_paquete(PEDIDO_DESCONEXION);
                    enviar_paquete(respuesta, socket_cliente);
                    log_info(km->logger, "Solicito que CPU se Desconecte");
                    eliminar_paquete(respuesta);
                    break;
                }

                default:
                    log_info(km->logger, "Código de Op: %d, no encontrado", codOp);
                    break;

            }
            list_destroy_and_destroy_elements(paquete, free);
            break;
        }
    }
}