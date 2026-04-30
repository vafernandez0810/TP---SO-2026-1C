#include "cpu.h"

instr_handler tabla[TOTAL_ENUM] ={
    [NOOP] = op_noop,
    [SET] = op_set,
    [SUM] = op_sum,
    [SUB] = up_sub,
    [JNZ] = op_jnz ,
    [COPY_MEM]= op_copy_memory,
    [MOV_IN]= op_mov_in,
    [MOV_OUT]= op_mov_out,
    [MUTEX_CREATE]= op_mutex_create,
    [MUTEX_LOCK]= op_mutex_lock,
    [MUTEX_UNLOCK]= op_mutex_unlock,
    [MEM_ALLOC] = op_mem_alloc,
    [MEM_FREE]= op_mem_free,
    [SLEEP]= op_sleep,
    [STDOUT]= op_stdout,
    [STDIN] = op_stdin,
    [INIT_PROC]= op_init_proc,
    [EXIT]= op_exit,
};



t_cpu *  inicializarCpu(int argc, char* argv[]){
    t_cpu * cpuInit = malloc(sizeof(t_cpu));

    cpuInit->config =  config_create(argv[1]);
    cpuInit->logLevel = config_get_string_value(cpuInit->config, "LOG_LEVEL");
    cpuInit->ipScheduler = config_get_string_value(cpuInit->config, "IP_SCHEDULER");
    cpuInit->puertoScheduler = config_get_string_value(cpuInit->config, "PUERTO_SCHEDULER");

    cpuInit->ipKernelMemory = config_get_string_value(cpuInit->config, "IP_KERNEL_MEMORY");
    cpuInit->puertoKernelMemory = config_get_string_value(cpuInit->config, "PUERTO_KERNEL_MEMORY");

    cpuInit->ipMemory = config_get_string_value(cpuInit->config, "IP_MEMORY");
    cpuInit->puertoMemory = config_get_string_value(cpuInit->config, "PUERTO_MEMORY");


    char buffer[50] = "Cpu_";
    strcat(buffer, argv[2]);
    strcat(buffer, "_log.log");
    cpuInit->logger= log_create (buffer, "[CPU]", 1, logLevelFromString(cpuInit->logLevel));
    log_debug(cpuInit->logger, "CPU INICIANDO...");
    return cpuInit;
}


int crearConexion(char *ip, char* puerto,t_log* logger){
    int socket = crear_conexion(ip, puerto);
    
    if(socket ==-1){
        log_debug(logger, "Error al conectar");
        int count= 0;
        while (count <=3 || socket != -1 )
        {
           socket = crear_conexion(ip, puerto);
           if(socket != -1) break; //validacion extra por si no rompe el ciclo cuano encuentra una conexion 
           log_debug(logger, "Error al conectar");
           sleep(2);
           count++;
        }
    }
    
    return socket;
}

void comunicarse_con_conexion(t_cpu* cpu,int socket, char* modulo, op_code codOp)
{

    t_paquete* paquete = crear_paquete(codOp);
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
    log_info(cpu->logger, "HNDSHAKE enviado");

    while(1)
    {
        log_info(cpu->logger, "Esperando Respuesta...");

        t_list* respuesta = recibir_paquete(socket);

        if (respuesta == NULL) {
            log_error(cpu->logger, "Se perdió la conexión con %s", modulo);
            break;
        }

        int codOp = *(int*)list_get(respuesta,0);

        switch(codOp)
        {

            case SCHEDULER_PID:
                log_info(cpu->logger, "%s Recibi un PID", modulo);
                char* pid = list_get(respuesta,1);
                log_info(cpu->logger, "PID:%s ", pid);
                cpu->pid_kernel = strdup(pid);
                break;

            case MEMORY_CONTEXT:
                log_info(cpu->logger, "%s Recibi el contexto de ", modulo);
                char* context = list_get(respuesta,1);
                break;

            case PEDIDO_DESCONEXION:

                log_info(cpu->logger, "%s me pide desconectarme, un saludo", modulo);
                return;

            default:
                log_info(cpu->logger, "A %d no lo conozco, me las tomo", codOp); 
                return;   
        }

        list_destroy_and_destroy_elements(respuesta, free);

    }

    liberar_conexion(socket);
};

void decode_execute(t_cpu* cpu , Intruction *inst){
    instr_handler funcion = tabla[inst->op];
    if(funcion != NULL){
        funcion(cpu, inst);
    }
}


void *hiloAtenderInstruccion(void* arg){
    t_cpu *cpu = (t_cpu*) arg;
    while(1){

        Intruction inst = fetch(cpu);
        decode_execute(cpu ,&inst);
    }

    return NULL;
}




Intruction fetch(t_cpu* cpu){
    t_paquete *paquete  = crear_paquete(PC_CPU);
    agregar_a_paquete(paquete, cpu->contexto->reg->pc, sizeof(int)); // el PC esta en veremos de como lo mando 
    enviar_paquete(paquete, cpu->socket_kernel_memory);

    t_list *respuesta = recibir_paquete(cpu->socket_kernel_memory);
    
    Intruction instr;

    instr.op = *(int*)list_get(respuesta,0);
    instr.val1 = (int* )list_get(respuesta,1);
    instr.val2 =(int* )list_get(respuesta,2);
    
    list_destroy_and_destroy_elements(respuesta, free);
    return instr;
}