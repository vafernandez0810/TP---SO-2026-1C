#include "io.h"


t_io* inicializar_io(int argc, char* argv[])
{
    t_io* io = malloc(sizeof(t_io));


    io->config           = config_create(argv[1]);
    io->log_level        = config_get_string_value(io->config, "LOG_LEVEL");
    io->ip_scheduler     = config_get_string_value(io->config, "IP_KERNEL_SCHEDULER");
    io->puerto_scheduler = config_get_string_value(io->config, "PUERTO_KERNEL_SCHEDULER");
    io->logger           = log_create("io.log", "I/O", true, logLevelFromString(io->log_level));

    return io;
}

void verificar_io(t_io* io)
{
    log_info(io->logger, "I/O Iniciado correctamente");
    log_info(io->logger, "Nivel de Log: %s", io->log_level);
    log_info(io->logger, "IP del Kernel Scheduler: %s", io->ip_scheduler);
    log_info(io->logger, "Puerto para Conectarse al Kernel Scheduler: %s", io->puerto_scheduler);
}

void enviar_conexion(t_io* io)
{
    int socket_scheduler = crear_conexion(io->ip_scheduler, io->puerto_scheduler);

    if (socket_scheduler == -1) {
        log_error(io->logger, "No pude conectarme al Scheduler");
        return;
    }

    log_info(io->logger, "Conexion Establecida con Kernel Scheduler");

    t_paquete* paquete = crear_paquete(IO_HANDSHAKE);
    enviar_paquete(paquete, socket_scheduler);
    eliminar_paquete(paquete);
    log_info(io->logger, "HNDSHAKE enviado");

    t_paquete* paquete2 = crear_paquete(IO_REQUEST);
    enviar_paquete(paquete2, socket_scheduler);
    eliminar_paquete(paquete2);
    log_info(io->logger, "REQUEST enviado");

    while(1)
    {
        log_info(io->logger, "Esperando Respuesta...");

        t_list* respuesta = recibir_paquete(socket_scheduler);

        if (respuesta == NULL) {
            log_error(io->logger, "Se perdió la conexión con el Scheduler");
            break;
        }

        int codOp = *(int*)list_get(respuesta,0);

        switch(codOp)
        {
            case PEDIDO_DESCONEXION:

                log_info(io->logger, "Planificador me pide desconectarme, un saludo");
                list_destroy_and_destroy_elements(respuesta, free);
                return;

            default:
                log_info(io->logger, "A %d no lo conozco, me las tomo", codOp);
                list_destroy_and_destroy_elements(respuesta, free);
                return;   
        }

        list_destroy_and_destroy_elements(respuesta, free);

    }

    liberar_conexion(socket_scheduler);

}