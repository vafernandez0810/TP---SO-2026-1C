#include "cpu.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

uint8_t* getRegistro(t_cpu* cpu, char* nombre)
{
    if (strcmp(nombre, "AX") == 0) return &cpu->contexto->ax;
    if (strcmp(nombre, "BX") == 0) return &cpu->contexto->bx;
    if (strcmp(nombre, "CX") == 0) return &cpu->contexto->cx;
    if (strcmp(nombre, "DX") == 0) return &cpu->contexto->dx;
    return NULL;
}

uint32_t* getRegistroExtendido(t_cpu* cpu, char* nombre)
{
    if (strcmp(nombre, "EAX") == 0) return &cpu->contexto->eax;
    if (strcmp(nombre, "EBX") == 0) return &cpu->contexto->ebx;
    if (strcmp(nombre, "ECX") == 0) return &cpu->contexto->ecx;
    if (strcmp(nombre, "EDX") == 0) return &cpu->contexto->edx;
    if (strcmp(nombre, "SI")  == 0) return &cpu->contexto->si;
    if (strcmp(nombre, "DI")  == 0) return &cpu->contexto->di;
    return NULL;
}

static int64_t leer_registro(t_cpu* cpu, char* nombre)
{
    uint8_t*  r8  = getRegistro(cpu, nombre);
    if (r8)  return (uint32_t)*r8;
    uint32_t* r32 = getRegistroExtendido(cpu, nombre);
    if (r32) return (uint32_t)*r32;
    return -1;
}

static bool escribir_registro(t_cpu* cpu, char* nombre, uint32_t valor)
{
    uint8_t* r8 = getRegistro(cpu, nombre);
    if (r8) { *r8 = (uint8_t)valor; return true; }

    uint32_t* r32 = getRegistroExtendido(cpu, nombre);
    if (r32) { *r32 = valor; return true; }

    log_error(cpu->logger, "[REGISTRO] Nombre inválido: %s", nombre);
    return false;
}

//Instrucciones simples

void op_noop(t_cpu* cpu, Instruccion* inst)
{
    cpu->contexto->pc++;
}

void op_set(t_cpu* cpu, Instruccion* inst)
{
    uint32_t valor = (uint32_t) atoi(inst->val2);
    escribir_registro(cpu, inst->val1, valor);
    cpu->contexto->pc++;
}

void op_sum(t_cpu* cpu, Instruccion* inst)
{
    int64_t v1 = leer_registro(cpu, inst->val1);
    int64_t v2 = leer_registro(cpu, inst->val2);
    escribir_registro(cpu, inst->val1, (uint32_t)(v1 + v2));
    cpu->contexto->pc++;
}

void op_sub(t_cpu* cpu, Instruccion* inst)
{
    int64_t v1 = leer_registro(cpu, inst->val1);
    int64_t v2 = leer_registro(cpu, inst->val2);
    escribir_registro(cpu, inst->val1, (uint32_t)(v1 - v2));
    cpu->contexto->pc++;
}

void op_jnz(t_cpu* cpu, Instruccion* inst)
{
    int64_t val = leer_registro(cpu, inst->val1);
    if (val != 0)
        cpu->contexto->pc = (uint32_t)(cpu->contexto->pc + atoi(inst->val2));
    else
        cpu->contexto->pc++;
}

void op_copy_memory(t_cpu* cpu, Instruccion* inst)
{
    int64_t val = leer_registro(cpu, inst->val1);
    escribir_registro(cpu, inst->val2, (uint32_t)val);
    cpu->contexto->pc++;
}

void op_stdout(t_cpu* cpu, Instruccion* inst)
{
    int64_t val = leer_registro(cpu, inst->val1);
    log_info(cpu->logger, "## PID: %d - STDOUT: %ld", cpu->pid_proceso, val);
    cpu->contexto->pc++;
}
/*
void op_mutex_create(t_cpu* cpu, Instruccion* inst)
{
    t_paquete* p = crear_paquete(MUTEX_CREATE);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);
    cpu->contexto->pc++;
}

void op_mutex_lock(t_cpu* cpu, Instruccion* inst)
{
    t_paquete* p = crear_paquete(MUTEX_LOCK);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);
    cpu->contexto->pc++;
}

void op_mutex_unlock(t_cpu* cpu, Instruccion* inst)
{
    t_paquete* p = crear_paquete(MUTEX_UNLOCK);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);
    cpu->contexto->pc++;
}
*/
void op_mov_in(t_cpu* cpu, Instruccion* inst)
{
    int64_t dir = leer_registro(cpu, inst->val2);
    if (dir < 0) dir = atoi(inst->val2);

    t_paquete* p = crear_paquete(KM_READ_MEM);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    uint32_t d = (uint32_t)dir;
    agregar_a_paquete(p, &d, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_kernel_memory);
    eliminar_paquete(p);

    t_list* resp = recibir_paquete(cpu->socket_kernel_memory);
    if (resp && *(int*)list_get(resp, 0) == KM_RESPONSE_READ) {
        uint32_t valor = *(uint32_t*) list_get(resp, 1);
        escribir_registro(cpu, inst->val1, valor);
    }
    if (resp) list_destroy_and_destroy_elements(resp, free);
    cpu->contexto->pc++;
}

void op_mov_out(t_cpu* cpu, Instruccion* inst)
{
    int64_t dir = leer_registro(cpu, inst->val1);
    if (dir < 0) dir = atoi(inst->val1);
    int64_t val = leer_registro(cpu, inst->val2);
    if (val < 0) val = atoi(inst->val2);

    t_paquete* p = crear_paquete(KM_WRITE_MEM);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    uint32_t d = (uint32_t)dir, v = (uint32_t)val;
    agregar_a_paquete(p, &d, sizeof(uint32_t));
    agregar_a_paquete(p, &v, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_kernel_memory);
    eliminar_paquete(p);
    cpu->contexto->pc++;
}

void op_mem_alloc(t_cpu* cpu, Instruccion* inst)
{
    int64_t tam = leer_registro(cpu, inst->val1);
    if (tam < 0) tam = atoi(inst->val1);

    t_paquete* p = crear_paquete(MEM_ALLOC);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    uint32_t t32 = (uint32_t)tam;
    agregar_a_paquete(p, &t32, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_kernel_memory);
    eliminar_paquete(p);

    t_list* resp = recibir_paquete(cpu->socket_kernel_memory);
    if (resp) {
        uint32_t dir = *(uint32_t*) list_get(resp, 1);
        escribir_registro(cpu, inst->val2, dir);
        list_destroy_and_destroy_elements(resp, free);
    }
    cpu->contexto->pc++;
}

void op_mem_free(t_cpu* cpu, Instruccion* inst)
{
    int64_t dir = leer_registro(cpu, inst->val1);
    if (dir < 0) dir = atoi(inst->val1);

    t_paquete* p = crear_paquete(MEM_FREE);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    uint32_t d32 = (uint32_t)dir;
    agregar_a_paquete(p, &d32, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_kernel_memory);
    eliminar_paquete(p);
    cpu->contexto->pc++;
}

//Syscalls — guardan contexto y desalojan

void op_sleep(t_cpu* cpu, Instruccion* inst)
{
    int64_t tiempo = leer_registro(cpu, inst->val1);
    if (tiempo < 0) tiempo = atoi(inst->val1);

    log_info(cpu->logger, "## PID: %d - SLEEP %ld", cpu->pid_proceso, tiempo);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    // Notificar al Scheduler: bloqueado por IO con el tiempo
    t_paquete* p = crear_paquete(CPU_BLOQUEADO_IO);
    agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
    int motivo = MOTIVO_IO;
    agregar_a_paquete(p, &motivo, sizeof(int));
    uint32_t t32 = (uint32_t)tiempo;
    agregar_a_paquete(p, &t32, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
}

void op_stdin(t_cpu* cpu, Instruccion* inst)
{
    log_info(cpu->logger, "## PID: %d - STDIN %s", cpu->pid_proceso, inst->val1);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);
    notificar_desalojo(cpu, MOTIVO_IO);

    cpu->ejecutando = false;
}
void op_init_proc(t_cpu* cpu, Instruccion* inst){
    char * nombre = inst->val1;
    int prioridad = atoi(inst->val2);
    t_paquete* paquete = crear_paquete(INIT_PROC);
    agregar_a_paquete(paquete , nombre, strlen(nombre)+1);
    agregar_a_paquete(paquete , &prioridad,sizeof(int) );
    enviar_paquete(paquete, cpu->socket_scheduler);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);
    // notificar_desalojo(cpu, INIT_PROC);
    cpu->ejecutando = false;
}
void op_exit(t_cpu* cpu, Instruccion* inst)
{
    log_info(cpu->logger, "## PID: %d - EXIT", cpu->pid_proceso);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);
    notificar_desalojo(cpu, EXIT_PROCESS);

    cpu->ejecutando = false;
}

void op_mutex_create(t_cpu* cpu, Instruccion* inst)
{
    // 1. Siempre avanzar el Program Counter ANTES de guardar el contexto
    cpu->contexto->pc++;
    
    // 2. Guardar el estado actual en Kernel Memory
    enviar_contexto_a_km(cpu);

    // 3. Empaquetar y enviar la Syscall al Kernel Scheduler
    t_paquete* p = crear_paquete(MUTEX_CREATE);

    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    // 4. ¡APAGAR EL CICLO! (Desalojo)
    cpu->ejecutando = false; 
    
    // Opcional: Podrías hacer un log local para la CPU
    log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MUTEX_CREATE", cpu->pid_proceso);
}

void op_mutex_lock(t_cpu* cpu, Instruccion* inst)
{
    // 1. Avanzar PC
    cpu->contexto->pc++;
    
    // 2. Guardar contexto en Memoria
    enviar_contexto_a_km(cpu);

    // 3. Avisar al Planificador
    t_paquete* p = crear_paquete(MUTEX_LOCK);
    
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    // 4. ¡APAGAR EL CICLO! (Desalojo por posible bloqueo)
    cpu->ejecutando = false;
    
    log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MUTEX_LOCK", cpu->pid_proceso);
}

void op_mutex_unlock(t_cpu* cpu, Instruccion* inst)
{
    // 1. Avanzar PC
    cpu->contexto->pc++;
    
    // 2. Guardar contexto en Memoria
    enviar_contexto_a_km(cpu);

    // 3. Avisar al Planificador
    t_paquete* p = crear_paquete(MUTEX_UNLOCK);
    
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    // 4. ¡APAGAR EL CICLO! (Desalojo porque podría despertar a otro proceso con mayor prioridad)
    cpu->ejecutando = false;
    
    log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MUTEX_UNLOCK", cpu->pid_proceso);
}