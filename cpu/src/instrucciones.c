#include "cpu.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifndef T_MS_INFO
#define T_MS_INFO
typedef struct {
    int socket;
    uint32_t offset;
    uint32_t tamanio;
} t_ms_info;
#endif

uint8_t* getRegistro(t_cpu* cpu, char* nombre)
{
    //if (strcmp(nombre, "PC") == 0) return &cpu->contexto->pc;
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

    // log_error(cpu->logger, "[REGISTRO] Nombre inválido: %s", nombre);
    return false;
}

uint32_t get_registro_size(char* reg) {
    if (strcmp(reg, "AX") == 0 || strcmp(reg, "BX") == 0 || strcmp(reg, "CX") == 0 || strcmp(reg, "DX") == 0) return 1;
    return 4;
}

t_ms_info* buscar_ms_cpu(t_cpu* cpu, uint32_t dir_fisica) {
    for (int i = 0; i < list_size(cpu->memory_sticks); i++) {
        t_ms_info* ms = list_get(cpu->memory_sticks, i);
        if (dir_fisica >= ms->offset && dir_fisica < ms->offset + ms->tamanio) {
            return ms;
        }
    }
    return NULL;
}

bool leer_fisico_cpu(t_cpu* cpu, uint32_t dir_fisica, uint32_t tamanio, void* dest) {
    uint32_t leido = 0;
    while(leido < tamanio) {
        uint32_t dir_actual = dir_fisica + leido;
        t_ms_info* ms = buscar_ms_cpu(cpu, dir_actual);
        if (!ms) return false;

        uint32_t dir_local = dir_actual - ms->offset;
        uint32_t esp_restante = ms->tamanio - dir_local;
        uint32_t a_leer = (esp_restante < (tamanio - leido)) ? esp_restante : (tamanio - leido);

        t_paquete* p = crear_paquete(MS_READ);
        agregar_a_paquete(p, &dir_local, sizeof(uint32_t));
        agregar_a_paquete(p, &a_leer, sizeof(uint32_t));
        enviar_paquete(p, ms->socket);
        eliminar_paquete(p);

        t_list* resp = recibir_paquete(ms->socket);
        if (!resp) return false;
        
        int cod = *(int*)list_get(resp, 0);
        if (cod == RESPONSE_MS_READ) {
            memcpy((char*)dest + leido, list_get(resp, 1), a_leer);
        } else {
            list_destroy_and_destroy_elements(resp, free);
            return false;
        }
        list_destroy_and_destroy_elements(resp, free);
        leido += a_leer;
    }
    return true;
}

bool escribir_fisico_cpu(t_cpu* cpu, uint32_t dir_fisica, uint32_t tamanio, void* src) {
    uint32_t escrito = 0;
    while(escrito < tamanio) {
        uint32_t dir_actual = dir_fisica + escrito;
        t_ms_info* ms = buscar_ms_cpu(cpu, dir_actual);
        if (!ms) return false;

        uint32_t dir_local = dir_actual - ms->offset;
        uint32_t esp_restante = ms->tamanio - dir_local;
        uint32_t a_escribir = (esp_restante < (tamanio - escrito)) ? esp_restante : (tamanio - escrito);

        t_paquete* p = crear_paquete(MS_WRITE);
        agregar_a_paquete(p, &dir_local, sizeof(uint32_t));
        agregar_a_paquete(p, &a_escribir, sizeof(uint32_t));
        agregar_a_paquete(p, (char*)src + escrito, a_escribir);
        enviar_paquete(p, ms->socket);
        eliminar_paquete(p);

        t_list* resp = recibir_paquete(ms->socket);
        if (!resp) return false;
        
        int cod = *(int*)list_get(resp, 0);
        list_destroy_and_destroy_elements(resp, free);
        if (cod != RESPONSE_MS_WRITE_OK) return false;

        escrito += a_escribir;
    }
    return true;
}

void op_noop(t_cpu* cpu, Instruccion* inst)
{
    cpu->contexto->pc++;
}

void op_set(t_cpu* cpu, Instruccion* inst)
{
    uint32_t valor = (uint32_t) atoi(inst->val2);
    
    if (strcmp(inst->val1, "PC") == 0) {
        cpu->contexto->pc = valor;
        return; 
    }
    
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
        // Salto absoluto al número de instrucción indicado, no relativo al PC actual
        cpu->contexto->pc = (uint32_t) atoi(inst->val2);
    else
        cpu->contexto->pc++;
}

void op_copy_memory(t_cpu* cpu, Instruccion* inst)
{
    int64_t val = leer_registro(cpu, inst->val1);
    escribir_registro(cpu, inst->val2, (uint32_t)val);
    cpu->contexto->pc++;
}

void op_mov_in(t_cpu* cpu, Instruccion* inst)
{
    uint32_t dir_logica = (uint32_t)leer_registro(cpu, "SI");
    uint32_t tam_registro = get_registro_size(inst->val1);
    uint32_t dir_fisica;

    if (!traducir_direccion(cpu, dir_logica, tam_registro, &dir_fisica)) {
        cpu->contexto->pc++;
        enviar_contexto_a_km(cpu);
        t_paquete* p = crear_paquete(KM_SEG_FAULT); 
        agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
        enviar_paquete(p, cpu->socket_scheduler);
        eliminar_paquete(p);
        cpu->ejecutando = false;
        return;
    }

    uint32_t valor = 0;
    if (leer_fisico_cpu(cpu, dir_fisica, tam_registro, &valor)) {
        escribir_registro(cpu, inst->val1, valor);
        // Log mínimo y obligatorio: Lectura/Escritura Memoria
        log_info(cpu->logger, "PID: %d - Accion: LEER - Direccion Fisica: %u - Valor: %u",
                 cpu->pid_proceso, dir_fisica, valor);
    } else {
        // log_error(cpu->logger, "Error de acceso físico en MOV_IN");
    }
    
    cpu->contexto->pc++;
}

void op_mov_out(t_cpu* cpu, Instruccion* inst)
{
    uint32_t dir_logica = (uint32_t)leer_registro(cpu, "DI");
    uint32_t tam_registro = get_registro_size(inst->val1);
    int64_t val = leer_registro(cpu, inst->val1);
    uint32_t valor = (uint32_t)val;

    uint32_t dir_fisica;
    if (!traducir_direccion(cpu, dir_logica, tam_registro, &dir_fisica)) {
        cpu->contexto->pc++;
        enviar_contexto_a_km(cpu);
        t_paquete* p = crear_paquete(KM_SEG_FAULT); 
        agregar_a_paquete(p, &cpu->pid_proceso, sizeof(int));
        enviar_paquete(p, cpu->socket_scheduler);
        eliminar_paquete(p);
        cpu->ejecutando = false;
        return;
    }

    if (escribir_fisico_cpu(cpu, dir_fisica, tam_registro, &valor)) {
        // Log mínimo y obligatorio: Lectura/Escritura Memoria
        log_info(cpu->logger, "PID: %d - Accion: ESCRIBIR - Direccion Fisica: %u - Valor: %u",
                 cpu->pid_proceso, dir_fisica, valor);
    } else {
        // log_error(cpu->logger, "Error de escritura física en MOV_OUT");
    }
    
    cpu->contexto->pc++;
}

// --------------------------- SYSCALLS ---------------------------

void op_mutex_create(t_cpu* cpu, Instruccion* inst)
{
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(MUTEX_CREATE);
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MUTEX_CREATE", cpu->pid_proceso);
}

void op_mutex_lock(t_cpu* cpu, Instruccion* inst)
{
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(MUTEX_LOCK);
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MUTEX_LOCK", cpu->pid_proceso);
}

void op_mutex_unlock(t_cpu* cpu, Instruccion* inst)
{
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(MUTEX_UNLOCK);
    agregar_a_paquete(p, inst->val1, strlen(inst->val1) + 1);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MUTEX_UNLOCK", cpu->pid_proceso);
}

void op_mem_alloc(t_cpu* cpu, Instruccion* inst)
{   
    int id_seg = atoi(inst->val1);
    int64_t tam = leer_registro(cpu, inst->val2);
    if (tam < 0) tam = atoi(inst->val2);
    int tamanio = (int)tam;

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(MEM_ALLOC);
    agregar_a_paquete(p, &id_seg, sizeof(int));
    agregar_a_paquete(p, &tamanio, sizeof(int));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MEM_ALLOC", cpu->pid_proceso);
}

void op_mem_free(t_cpu* cpu, Instruccion* inst)
{
    int id_seg = atoi(inst->val1);
    
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(MEM_FREE);
    agregar_a_paquete(p, &id_seg, sizeof(int));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: MEM_FREE", cpu->pid_proceso);
}

void op_sleep(t_cpu* cpu, Instruccion* inst)
{
    int64_t tiempo = leer_registro(cpu, inst->val1);
    if (tiempo < 0) tiempo = atoi(inst->val1);
    int milisegundos = (int)tiempo;

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(SLEEP);
    agregar_a_paquete(p, &milisegundos, sizeof(int));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: SLEEP", cpu->pid_proceso);
}

void op_stdin(t_cpu* cpu, Instruccion* inst)
{
    uint32_t dir_logica = (uint32_t)leer_registro(cpu, inst->val1);
    uint32_t tam = (uint32_t)leer_registro(cpu, inst->val2);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(STDIN);
    agregar_a_paquete(p, &dir_logica, sizeof(uint32_t));
    agregar_a_paquete(p, &tam, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: STDIN", cpu->pid_proceso);
}

void op_stdout(t_cpu* cpu, Instruccion* inst)
{
    uint32_t dir_logica = (uint32_t)leer_registro(cpu, inst->val1);
    uint32_t tam = (uint32_t)leer_registro(cpu, inst->val2);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(STDOUT);
    agregar_a_paquete(p, &dir_logica, sizeof(uint32_t));
    agregar_a_paquete(p, &tam, sizeof(uint32_t));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: STDOUT", cpu->pid_proceso);
}

void op_init_proc(t_cpu* cpu, Instruccion* inst)
{
    char* path = inst->val1;
    int prioridad = atoi(inst->val2);

    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(INIT_PROC);
    agregar_a_paquete(p, path, strlen(path) + 1);
    agregar_a_paquete(p, &prioridad, sizeof(int));
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: INIT_PROC", cpu->pid_proceso);
}

void op_exit(t_cpu* cpu, Instruccion* inst)
{
    cpu->contexto->pc++;
    enviar_contexto_a_km(cpu);

    t_paquete* p = crear_paquete(EXIT_PROCESS);
    enviar_paquete(p, cpu->socket_scheduler);
    eliminar_paquete(p);

    cpu->ejecutando = false;
    // log_info(cpu->logger, "## PID: %d - Desalojado por Syscall: EXIT", cpu->pid_proceso);
}

bool traducir_direccion(t_cpu* cpu, uint32_t dir_logica, uint32_t tamanio_acceso, uint32_t* dir_fisica_out)
{
    if (cpu->tam_max_segmento <= 0) {
        // log_error(cpu->logger, "[MMU] TAM_MAX_SEGMENTO no configurado");
        return false;
    }

    int num_segmento = dir_logica / cpu->tam_max_segmento;
    uint32_t desplazamiento = dir_logica % cpu->tam_max_segmento;

    t_segmento_serializable* segmento = NULL;
    for (int i = 0; i < list_size(cpu->tabla_segmentos); i++) {
        t_segmento_serializable* seg = list_get(cpu->tabla_segmentos, i);
        if (seg->id_segmento == num_segmento) {
            segmento = seg;
            break;
        }
    }

    if (segmento == NULL) {
        // log_error(cpu->logger, "## PID: %d - Segmentation Fault - Segmento %d no existe", cpu->pid_proceso, num_segmento);
        return false;
    }

    uint32_t tam_segmento = segmento->limite - segmento->base;
    if (desplazamiento + tamanio_acceso > tam_segmento) {
        // log_error(cpu->logger, "## PID: %d - Segmentation Fault - Acceso fuera del segmento %d", cpu->pid_proceso, num_segmento);
        return false;
    }

    *dir_fisica_out = segmento->base + desplazamiento;
    return true;
}