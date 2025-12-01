#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

// -------------------------------------------------------
// Constates del sistema de archivos

#define DISK_SIZE 1048576    // 1 MB de almacenamiento simulado
#define BLOCK_SIZE 512       // Tamaño de bloque fijo
#define MAX_FILES 100        // Número máximo de archivos
#define MAX_FILENAME 32      // Longitud máxima del nombre
#define NUM_BLOCKS (DISK_SIZE / BLOCK_SIZE) // Cantidad total de bloques 


// Un archivo en el directorio
typedef struct {
    char name[MAX_FILENAME]; //[#] -> para el largo del archivo
    int size;           // reserva de bytes
    int start_block;    // Índice del primer bloque en la FAT
    bool is_active;     // True si la entrada está en uso
} FileEntry; // estructura del directorio

//Simulación del Hardware 
char virtual_disk[DISK_SIZE];   // disco
int fat[NUM_BLOCKS];            // File Allocation Table 
FileEntry directory[MAX_FILES]; // Directorio raíz - 

// -------------------------------------------------------
// Funciones auxiliares 

// inicialización del sistema de archivos
void init_fs() {
    // FAT: -1 indica libre, -2 indica fin de archivo
    for (int i = 0; i < NUM_BLOCKS; i++) {
        fat[i] = -1; 
    }
    // Se inicia el directorio
    for (int i = 0; i < MAX_FILES; i++) {
        directory[i].is_active = false;
    }
    memset(virtual_disk, 0, DISK_SIZE); // Se limpia el disco simulado
    printf("Sistema de archivos inicializado. Bloques: %d, Tamaño: %d bytes.\n", NUM_BLOCKS, DISK_SIZE);
}

// Busca un archivo por nombre y retorna su índice 
int find_file(const char *name) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (directory[i].is_active && strcmp(directory[i].name, name) == 0) {
            return i;
        }
    }
    return -1; // No encontrado
}

// Cuenta cuántos bloques libres hay
int count_free_blocks() {
    int count = 0;
    for (int i = 0; i < NUM_BLOCKS; i++) {
        if (fat[i] == -1) count++;
    }
    return count;
}

// -------------------------------------------------------
// Operaciones 

// CREATE <nombre> <tamaño> 
void fs_create(char *name, int size) {
    if (find_file(name) != -1) {
        printf("Error: El archivo '%s' ya existe.\n", name);
        return;
    }

    int blocks_needed = (size + BLOCK_SIZE - 1) / BLOCK_SIZE;

    // Se verifica espacio en bloques 
    if (count_free_blocks() < blocks_needed) {
        printf("Error: No hay suficiente espacio en disco (Bloques insuficientes).\n");
        return;
    }

    // Buscar entrada libre en el directorio
    int dir_index = -1;
    for (int i = 0; i < MAX_FILES; i++) {
        if (!directory[i].is_active) {
            dir_index = i;
            break;
        }
    }
    // Si no hay espacio en el directorio
    if (dir_index == -1) {
        printf("Error: Directorio lleno (Máximo %d archivos).\n", MAX_FILES);
        return;
    }

    int previous_block = -1;
    int starting_block = -1;
    int allocated = 0;

    for (int i = 0; i < NUM_BLOCKS && allocated < blocks_needed; i++) {
        if (fat[i] == -1) { // Bloque libre encontrado
            if (previous_block == -1) {
                starting_block = i; // Primer bloque del archivo
            } else {
                fat[previous_block] = i; // Enlazar anterior con el actual
            }
            previous_block = i;
            allocated++;
        }
    }
    fat[previous_block] = -2; //fin de cadena

    // Guardar en el directorio 
    strncpy(directory[dir_index].name, name, MAX_FILENAME);
    directory[dir_index].size = size;
    directory[dir_index].start_block = starting_block;
    directory[dir_index].is_active = true;

    printf("Archivo '%s' creado exitosamente. Ocupa %d bloques.\n", name, blocks_needed);
}

//  WRITE <nombre> <offset> <data> 
void fs_write(char *name, int offset, char *data) {
    int file_idx = find_file(name);
    if (file_idx == -1) {
        printf("Error: Archivo no encontrado.\n"); // 
        return;
    }

    int data_len = strlen(data);
    
    // Validar límites 
    if (offset + data_len > directory[file_idx].size) {
        printf("Error: Intento de escritura fuera de los limites del archivo (Overflow).\n");
        return;
    }

    // Navegar a través de la FAT hasta el bloque correcto basado en el offset
    int current_block = directory[file_idx].start_block;
    int current_offset = 0;
    
    // Saltar bloques hasta llegar al offset deseado
    while (offset >= BLOCK_SIZE) {
        if (current_block == -2) break; // Seguridad
        current_block = fat[current_block];
        offset -= BLOCK_SIZE;
        current_offset += BLOCK_SIZE; // Rastro absoluto (opcional)
    }

    // Escribir datos (puede abarcar múltiples bloques)
    int data_written = 0;
    while (data_written < data_len && current_block != -2) {
        int space_in_block = BLOCK_SIZE - offset;
        int to_write = (data_len - data_written < space_in_block) ? (data_len - data_written) : space_in_block;

        // Escribir en memoria simulada 
        // Dirección física = (IndiceBloque * 512) + desplazamiento interno
        memcpy(&virtual_disk[current_block * BLOCK_SIZE + offset], &data[data_written], to_write);

        data_written += to_write;
        offset = 0; // el offset interno comienza en 0
        
        if (data_written < data_len) {
            current_block = fat[current_block]; // Avanzar al siguiente bloque
        }
    }
    printf("Escritura exitosa en '%s'.\n", name);
}

// READ <nombre> <offset> <tamaño> 
void fs_read(char *name, int offset, int size) {
    int file_idx = find_file(name);
    if (file_idx == -1) {
        printf("Error: Archivo no encontrado.\n");
        return;
    }

    // Validar límites 
    if (offset + size > directory[file_idx].size) {
        printf("Error: Intento de lectura fuera de los limites del archivo.\n");
        return;
    }

    int current_block = directory[file_idx].start_block;
    
    // Saltar bloques hasta el offset
    int temp_offset = offset;
    while (temp_offset >= BLOCK_SIZE) {
        current_block = fat[current_block];
        temp_offset -= BLOCK_SIZE;
    }

    printf("Salida: \"");
    int bytes_read = 0;
    while (bytes_read < size && current_block != -2) {
        int space_in_block = BLOCK_SIZE - temp_offset;
        int to_read = (size - bytes_read < space_in_block) ? (size - bytes_read) : space_in_block;

        // Leer e imprimir
        for (int i = 0; i < to_read; i++) {
            putchar(virtual_disk[current_block * BLOCK_SIZE + temp_offset + i]);
        }

        bytes_read += to_read;
        temp_offset = 0; // Resetear offset
        current_block = fat[current_block];
    }
    printf("\"\n");
}

// DELETE <nombre> 
void fs_delete(char *name) {
    int file_idx = find_file(name);
    if (file_idx == -1) {
        printf("Error: Archivo no encontrado.\n");
        return;
    }

    // Se liberan los bloques 
    int current_block = directory[file_idx].start_block;
    while (current_block != -2) {
        int next_block = fat[current_block];
        fat[current_block] = -1; // Marcar como libre
        current_block = next_block;
    }

    // Liberar entrada en directorio
    directory[file_idx].is_active = false;
    printf("Archivo '%s' eliminado correctamente.\n", name);
}

//  LIST 
void fs_list() {
    printf("\n--- LISTADO DE ARCHIVOS ---\n");
    int count = 0;
    for (int i = 0; i < MAX_FILES; i++) {
        if (directory[i].is_active) {
            printf("%s \t %d bytes\n", directory[i].name, directory[i].size);
            count++;
        }
    }
    if (count == 0) printf("(no hay archivos)\n"); //
    printf("---------------------------\n");
}

// -------------------------------------------------------
// Main

int main() {
    char input[256];
    char *cmd, *arg1, *arg2, *arg3;

    init_fs();

    printf("Simulador de Sistema de Archivos. Escriba un comando (CREATE, WRITE, READ, DELETE, LIST, EXIT)\n");
    //Usamos un bucle hasta EXIT 
    while (true) {
        printf("> ");
        if (!fgets(input, sizeof(input), stdin)) break;

        // Eliminar salto de línea
        input[strcspn(input, "\n")] = 0;

        // Tokenizar entrada
        cmd = strtok(input, " ");
        if (!cmd) continue;

        if (strcmp(cmd, "EXIT") == 0) break;

        if (strcmp(cmd, "CREATE") == 0) {
            arg1 = strtok(NULL, " "); // Nombre
            arg2 = strtok(NULL, " "); // Tamaño
            if (arg1 && arg2) fs_create(arg1, atoi(arg2));
            else printf("Uso: CREATE <nombre> <tamaño>\n");
        } 
        else if (strcmp(cmd, "WRITE") == 0) {
            arg1 = strtok(NULL, " "); // Nombre
            arg2 = strtok(NULL, " "); // Offset
            arg3 = strtok(NULL, "\""); // Data (simple parsing for quotes)
            
            if (arg1 && arg2 && arg3) fs_write(arg1, atoi(arg2), arg3);
            else printf("Uso: WRITE <nombre> <offset> \"<data>\"\n");
        }
        else if (strcmp(cmd, "READ") == 0) {
            arg1 = strtok(NULL, " "); // Nombre
            arg2 = strtok(NULL, " "); // Offset
            arg3 = strtok(NULL, " "); // Tamaño
            if (arg1 && arg2 && arg3) fs_read(arg1, atoi(arg2), atoi(arg3));
            else printf("Uso: READ <nombre> <offset> <tamaño>\n");
        }
        else if (strcmp(cmd, "DELETE") == 0) {
            arg1 = strtok(NULL, " ");
            if (arg1) fs_delete(arg1);
            else printf("Uso: DELETE <nombre>\n");
        }
        else if (strcmp(cmd, "LIST") == 0) {
            fs_list();
        }
        else {
            printf("Comando desconocido.\n");
        }
    }

    return 0;
}