#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/string.h>
#include "utils.h"


#define CFG_IP_KERNEL_MEMORY     "IP_KERNEL_MEMORY"
#define CFG_PUERTO_KERNEL_MEMORY "PUERTO_KERNEL_MEMORY"
#define CFG_IP_CPU                  "IP_CPU"
#define CFG_PUERTO_CPU              "PUERTO_CPU"
#define CFG_LOG_LEVEL               "LOG_LEVEL"
t_log* logger;
int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <memory_stick.config>\n", argv[0]);
        return 1;
    }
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

    return 0;

}
