#include <commons/string.h>
#include <commons/config.h>
#include "memory_stick.h"

int main(int argc, char* argv[]) {
    if (argc != 3) {
        printf("Uso: ./bin/memory_stick [archivo_config] [Tamanio]\n");
        return EXIT_FAILURE;    
    }

    t_memory_stick* ms = inicializar_memory_stick(argc, argv);

    verificar_memory_stick(ms);

    enviar_conexion(ms);

    ms->socket = iniciar_servidor(ms->puerto_escucha);

    atender_conexiones(ms);
   

    return 0;

}

    /*
    t_config* cfg = config_create(argv[1]);
    if (!cfg) {
        fprintf(stderr, "No se pudo abrir el archivo de configuracion: %s\n", argv[1]);
        return 2;
    }

    const char* slog = config_has_property(cfg, CFG_LOG_LEVEL)
                       ? config_get_string_value(cfg, CFG_LOG_LEVEL) : "INFO";
    t_log_level nivel = LOG_LEVEL_INFO;
    if      (!strcasecmp(slog, "DEBUG")) nivel = LOG_LEVEL_DEBUG;
    else if (!strcasecmp(slog, "WARN"))  nivel = LOG_LEVEL_WARNING;
    else if (!strcasecmp(slog, "ERROR")) nivel = LOG_LEVEL_ERROR;
    logger = log_create("memory_stick.log", "MEMORY_STICK", 1, nivel);

    char* ip_kernel_memory   = config_get_string_value(cfg, CFG_IP_KERNEL_MEMORY);
    char* puerto_kernel_memory = config_get_string_value(cfg, CFG_PUERTO_KERNEL_MEMORY);

    char* ip_cpu  = config_get_string_value(cfg, CFG_IP_CPU);
    int   puerto_cpu = config_get_int_value(cfg, CFG_PUERTO_CPU);

    log_info(logger,
        "Configuracion cargada: KM=%s:%s CPU=%s:%d",
        ip_kernel_memory, puerto_kernel_memory,ip_cpu, puerto_cpu);
    

    int socket_cliente_ms = crear_conexion(ip_kernel_memory, puerto_kernel_memory);

    if (socket_cliente_ms == -1) {
        log_error(logger, "No se pudo conectar al Kernel Memory en %s:%s",
                  ip_kernel_memory, puerto_kernel_memory);
        return 3;
    }

    log_info(logger, "Conectando al Kernel Memory en %s:%s",
             ip_kernel_memory, puerto_kernel_memory);

    // enviar_mensaje("Hola", socket_cliente_ms);
    t_paquete * paquete  = crear_paquete(PAQUETE);
    char* mensaje = "hola";

    agregar_a_paquete(paquete, mensaje,strlen(mensaje)+1 );
    enviar_paquete(paquete, socket_cliente_ms);
    */

