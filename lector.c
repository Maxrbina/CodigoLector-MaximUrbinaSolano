#include <stdio.h>
#include <stdlib.h>   // getenv
#include <string.h>

// el archivo se busca dentro del HOME
// Archivo a revisar. Se busca dentro de la carpeta HOME del usuario que ejecuta el programa
#define ARCHIVO "Descargas/ejemplo.txt"

// revisa que la linea empiece con la palabra (ej. "if" seguido de espacio o '(')
int empieza(char *l, char *palabra) {
    int n = strlen(palabra);
    return strncmp(l, palabra, n) == 0 && (l[n] == ' ' || l[n] == '(');
}

// saca el nombre antes del '(' y dice si la linea es una llamada a funcion
int es_llamada(char *l, char *nombre) {
    int i = 0;
    while ((l[i] >= 'a' && l[i] <= 'z') || (l[i] >= 'A' && l[i] <= 'Z') ||
           (l[i] >= '0' && l[i] <= '9') || l[i] == '_') {
        nombre[i] = l[i];
        i++;
    }
    nombre[i] = '\0';
    return i > 0 && l[i] == '(';
}

// funciones que el programa conoce
int conocida(char *nombre) {
    char *lista[] = {"printf", "scanf", "puts", "gets", "getchar", "return",
                     "strlen", "strcpy", "strcmp", "fopen", "fclose", "free", "exit"};
    for (int i = 0; i < 13; i++)
        if (strcmp(nombre, lista[i]) == 0) return 1;
    return 0;
}

int main() {
    char nombre[300], linea[256], fn[256];
    char *home = getenv("HOME");           // carpeta personal, ej: /home/maxim
    int num = 0, llaves = 0, errores = 0;

    if (home == NULL) {
        printf("No se encontro la variable HOME\n");
        return 1;
    }
    snprintf(nombre, sizeof(nombre), "%s/%s", home, ARCHIVO);   // /home/maxim/Descargas/ejemplo.txt

    FILE *f = fopen(nombre, "r");
    if (f == NULL) {
        printf("No se pudo abrir el archivo: %s\n", nombre);
        return 1;
    }
    printf("Leyendo: %s\n\n", nombre);

    while (fgets(linea, sizeof(linea), f)) {
        num++;
        linea[strcspn(linea, "\r\n")] = '\0';

        char *l = linea;                      // quitar espacios del inicio
        while (*l == ' ' || *l == '\t') l++;
        if (*l == '\0' || strncmp(l, "//", 2) == 0 || strncmp(l, "/*", 2) == 0) continue;
        int len = strlen(l);
        char ultimo = l[len - 1];
        int comillas = 0, abre = 0, cierra = 0;

        for (int i = 0; i < len; i++) {       // contar simbolos
            if (l[i] == '"') comillas++;
            if (l[i] == '(') abre++;
            if (l[i] == ')') cierra++;
            if (l[i] == '{') llaves++;
            if (l[i] == '}') llaves--;
        }

        if (strncmp(l, "#include", 8) == 0) {
            if ((strchr(l, '<') && strchr(l, '>')) || comillas == 2)
                printf("Linea %d: OK, include bien\n", num);
            else {
                printf("Linea %d: ERROR, el include debe ser <x.h> o \"x.h\"\n", num);
                errores++;
            }
        }
        else if (empieza(l, "printf")) {
            if (l[6] != '(') {
                printf("Linea %d: ERROR, falta '(' despues de printf\n", num);
                errores++;
            } else if (comillas == 0 || comillas % 2 != 0) {
                printf("Linea %d: ERROR, faltan comillas en el printf\n", num);
                errores++;
            } else if (abre != cierra) {
                printf("Linea %d: ERROR, parentesis sin cerrar en el printf\n", num);
                errores++;
            } else if (ultimo != ';') {
                printf("Linea %d: ERROR, falta ';' en el printf\n", num);
                errores++;
            } else
                printf("Linea %d: OK, printf bien\n", num);
        }
        else if (empieza(l, "if") || empieza(l, "while") || empieza(l, "for")) {
            if (abre == 0 || abre != cierra) {
                printf("Linea %d: ERROR, parentesis mal en la condicion\n", num);
                errores++;
            } else
                printf("Linea %d: OK, condicion/ciclo bien\n", num);
        }
        else if (empieza(l, "int") || empieza(l, "float") || empieza(l, "char") || empieza(l, "double")) {
            if (strchr(l, '(')) {
                if (abre != cierra) {
                    printf("Linea %d: ERROR, parentesis sin cerrar en la funcion\n", num);
                    errores++;
                } else
                    printf("Linea %d: OK, funcion\n", num);
            } else if (ultimo != ';') {
                printf("Linea %d: ERROR, falta ';' en la declaracion\n", num);
                errores++;
            } else
                printf("Linea %d: OK, declaracion bien\n", num);
        }
        else if (es_llamada(l, fn)) {
            if (abre != cierra) {
                printf("Linea %d: ERROR, parentesis sin cerrar en %s\n", num, fn);
                errores++;
            } else if (ultimo != ';') {
                printf("Linea %d: ERROR, falta ';' despues de %s(...)\n", num, fn);
                errores++;
            } else if (!conocida(fn)) {
                printf("Linea %d: ERROR, no conozco la funcion '%s' (revisa como la escribiste)\n", num, fn);
                errores++;
            } else
                printf("Linea %d: OK, llamada a %s bien\n", num, fn);
        }
        else if (abre != cierra) {
            printf("Linea %d: ERROR, parentesis sin cerrar\n", num);
            errores++;
        }
        else if (ultimo == '{' || ultimo == '}' || ultimo == ';' || strncmp(l, "else", 4) == 0) {
            printf("Linea %d: OK\n", num);
        }
        else {
            printf("Linea %d: ERROR, falta ';'\n", num);
            errores++;
        }
    }
    fclose(f);

    if (llaves != 0) {
        printf("ERROR: las llaves { } no estan balanceadas\n");
        errores++;
    }
    printf("\nTotal de errores: %d\n", errores);
    return 0;
}