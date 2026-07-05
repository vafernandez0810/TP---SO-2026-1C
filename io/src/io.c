#include "io.h"

t_io* inicializar_io(int argc, char* argv[])
{
    t_io* io = malloc(sizeof(t_io));

    io->config           = config_create(argv[1]);
    io->log_level        = config_get_string_value(io->config, "LOG_LEVEL");
    io->ip_scheduler     = config_get_string_value(io->config, "IP_KERNEL_SCHEDULER");
    io->puerto_scheduler = config_get_string_value(io->config, "PUERTO_KERNEL_SCHEDULER");
    io->tipo             = argv[2];

    /* log con nombre dinamico segun el tipo, ej: "io_SLEEP.log" */
    char logfile[64];
    snprintf(logfile, sizeof(logfile), "io_%s.log", io->tipo);
    io->logger = log_create(logfile, "I/O", true, logLevelFromString(io->log_level));

    return io;
}

void verificar_io(t_io* io)
{
    log_info(io->logger, "I/O Iniciado correctamente - Tipo: %s", io->tipo);
    log_info(io->logger, "IP del Kernel Scheduler: %s", io->ip_scheduler);
    log_info(io->logger, "Puerto del Kernel Scheduler: %s", io->puerto_scheduler);
}

void ejecutar_sleep(t_io* io, int socket_ks, uint32_t pid, uint32_t tiempo_ms)
{
    log_info(io->logger, "## PID: %u - Inicio de IO", pid);
    log_info(io->logger, "## PID: %u - Haciendo sleep por %u milisegundos.", pid, tiempo_ms);

    usleep((useconds_t)tiempo_ms * 1000);

    log_info(io->logger, "## PID: %u - Fin de IO", pid);

    t_paquete* done = crear_paquete(IO_DONE);
    agregar_a_paquete(done, &pid, sizeof(uint32_t));
    enviar_paquete(done, socket_ks);
    eliminar_paquete(done);
}

void ejecutar_stdin(t_io* io, int socket_ks, uint32_t pid, uint32_t size)
{
    log_info(io->logger, "## PID: %u - Inicio de IO", pid);
    log_info(io->logger, "## PID: %u - Ingrese %u cantidad de caracteres:", pid, size);

    /* leer del teclado; calloc garantiza padding con '\0' */
    char* buffer = calloc(size + 1, 1);
    char  temp[4096];
    if (fgets(temp, sizeof(temp), stdin)) {
        size_t len = strlen(temp);
        if (len > 0 && temp[len - 1] == '\n') { temp[len - 1] = '\0'; len--; }
        memcpy(buffer, temp, len < size ? len : size);
    }

    log_info(io->logger, "## PID: %u - Fin de IO", pid);

    /* notificar KS con los datos leidos (exactamente 'size' bytes) */
    t_paquete* done = crear_paquete(IO_DONE);
    agregar_a_paquete(done, &pid, sizeof(uint32_t));
    agregar_a_paquete(done, buffer, size);
    enviar_paquete(done, socket_ks);
    eliminar_paquete(done);

    free(buffer);
}

void ejecutar_stdout(t_io* io, int socket_ks, uint32_t pid,
                             uint32_t size, char* data)
{
    log_info(io->logger, "## PID: %u - Inicio de IO", pid);

    /* imprimir como string; asegurar terminador nulo */
    char* display = malloc(size + 1);
    memcpy(display, data, size);
    display[size] = '\0';

    log_info(io->logger, "## PID: %u - %s", pid, display);
    free(display);

    log_info(io->logger, "## PID: %u - Fin de IO", pid);

    t_paquete* done = crear_paquete(IO_DONE);
    agregar_a_paquete(done, &pid, sizeof(uint32_t));
    enviar_paquete(done, socket_ks);
    eliminar_paquete(done);
}

void enviar_conexion(t_io* io)
{
    int socket_ks = crear_conexion(io->ip_scheduler, io->puerto_scheduler);
    if (socket_ks == -1) {
        log_error(io->logger, "No pude conectarme al Kernel Scheduler");
        return;
    }

    t_paquete* hs = crear_paquete(IO_HANDSHAKE);
    agregar_a_paquete(hs, io->tipo, strlen(io->tipo) + 1);
    enviar_paquete(hs, socket_ks);
    eliminar_paquete(hs);

    log_info(io->logger, "## Conectado a Kernel Scheduler");

    while (1) {
        t_list* paquete = recibir_paquete(socket_ks);
        if (paquete == NULL) {
            log_error(io->logger, "Se perdio la conexion con el Kernel Scheduler");
            break;
        }

        int codOp = *(int*)list_get(paquete, 0);

        switch (codOp) {

            case IO_REQUEST: {
                uint32_t pid = *(uint32_t*)list_get(paquete, 1);

                if (strcmp(io->tipo, "SLEEP") == 0) {
                    uint32_t tiempo_ms = *(uint32_t*)list_get(paquete, 2);
                    list_destroy_and_destroy_elements(paquete, free);
                    ejecutar_sleep(io, socket_ks, pid, tiempo_ms);

                } else if (strcmp(io->tipo, "STDIN") == 0) {
                    uint32_t size = *(uint32_t*)list_get(paquete, 2);
                    list_destroy_and_destroy_elements(paquete, free);
                    ejecutar_stdin(io, socket_ks, pid, size);

                } else if (strcmp(io->tipo, "STDOUT") == 0) {
                    uint32_t size = *(uint32_t*)list_get(paquete, 2);
                    char*    data =  (char*)    list_get(paquete, 3);
                    char* data_copy = malloc(size);
                    memcpy(data_copy, data, size);
                    list_destroy_and_destroy_elements(paquete, free);
                    ejecutar_stdout(io, socket_ks, pid, size, data_copy);
                    free(data_copy);

                } else {
                    log_error(io->logger, "Tipo de IO desconocido: %s", io->tipo);
                    list_destroy_and_destroy_elements(paquete, free);
                }
                continue;
            }

            case PEDIDO_DESCONEXION:
                log_info(io->logger, "Kernel Scheduler solicita desconexion");
                list_destroy_and_destroy_elements(paquete, free);
                liberar_conexion(socket_ks);
                return;

            default:
                log_info(io->logger, "Opcode desconocido: %d", codOp);
                list_destroy_and_destroy_elements(paquete, free);
                break;
        }
    }

    liberar_conexion(socket_ks);
}

