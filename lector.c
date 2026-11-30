#include <stdio.h>
#include <stdlib.h>   // getenv
#include <string.h>

// Archivo a revisar. Se busca dentro de la carpeta HOME del usuario que ejecuta el programa
#define ARCHIVO "Descargas/ejemplo.txt"

// variable global 
int total_ok = 0, total_error = 0;                    // contadores del resumen
int llaves = 0;                                      // llaves { abiertas en todo el archivo
int abre = 0, cierra = 0, comillas = 0;              // simbolos de la linea actual
char actual[256];                                    // la linea actual (para mostrarla si hay error)

// funcion empieza() 
// revisa que la linea empiece con la palabra (ej. "if" seguido de espacio o '(')
int empieza(char *l, char *palabra) {
    int n = strlen(palabra);
    return strncmp(l, palabra, n) == 0 && (l[n] == ' ' || l[n] == '(');
}

// funciones ok() y mal() 
// ---------- mensajes (antes se repetia el printf y el errores++ en cada linea) ----------
void ok(int num, char *msg) {
    printf("Linea %3d: [OK]     %s\n", num, msg);
    total_ok++;
}

void mal(int num, char *msg) {
    printf("Linea %3d: [ERROR]  %s\n", num, msg);
    if (actual[0] != '\0') printf("           >> %s\n", actual);   // muestra la linea con el error
    total_error++;
}

// es_llamada() y conocida() 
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

// funciones que el programa conoce (si usas una tuya, agregala aqui)
char *conocidas[] = {"printf", "scanf", "puts", "gets", "fgets", "getchar", "putchar",
                     "strlen", "strcpy", "strcmp", "strcat", "fopen", "fclose",
                     "malloc", "free", "exit", "rand", "srand", "abs", "sqrt", "pow", NULL};

int conocida(char *nombre) {
    for (int k = 0; conocidas[k] != NULL; k++)
        if (strcmp(nombre, conocidas[k]) == 0) return 1;
    return 0;
}

// revisar_linea(): aqui queda toda la cadena de revisiones
// revisa UNA linea (ya limpia) y dice si esta bien o mal
void revisar_linea(char *l, int num) {
    char texto[400];
    char ultimo = l[strlen(l) - 1];
    char fn[256];
    if (strncmp(l, "#include", 8) == 0) {
        if ((strchr(l, '<') && strchr(l, '>')) || comillas == 2)
            ok(num, "include bien");
        else
            mal(num, "el include debe ser <x.h> o \"x.h\"");
    }
    else if (l[0] == '#') {
        ok(num, "directiva correcta");          // #define, #ifdef ...
    }
    else if (empieza(l, "printf")) {
        if (l[6] != '(') mal(num, "falta '(' despues de printf");
        else if (comillas == 0 || comillas % 2 != 0) mal(num, "faltan comillas en el printf");
        else if (abre != cierra) mal(num, "parentesis sin cerrar en el printf");
        else if (ultimo != ';') mal(num, "falta ';' en el printf");
        else ok(num, "printf bien");
    }
    else if (empieza(l, "if") || empieza(l, "while") || empieza(l, "for")) {
        if (abre == 0 || abre != cierra) mal(num, "parentesis mal en la condicion");
        else ok(num, "condicion/ciclo bien");
    }
    else if (empieza(l, "int") || empieza(l, "float") || empieza(l, "char") || empieza(l, "double")) {
        if (strchr(l, '(')) {
            if (abre != cierra) mal(num, "parentesis sin cerrar en la funcion");
            else ok(num, "funcion bien");
        }
        else if (ultimo != ';') mal(num, "falta ';' en la declaracion");
        else ok(num, "declaracion bien");
    }
    else if (es_llamada(l, fn)) {
        if (abre != cierra) {
            sprintf(texto, "parentesis sin cerrar en %s(...)", fn);
            mal(num, texto);
        } else if (ultimo != ';') {
            sprintf(texto, "falta ';' despues de %s(...)", fn);
            mal(num, texto);
        } else if (!conocida(fn)) {
            sprintf(texto, "no conozco la funcion '%s' (revisa como la escribiste)", fn);
            mal(num, texto);
        } else {
            sprintf(texto, "llamada a %s correcta", fn);
            ok(num, texto);
        }
    }
    else if (abre != cierra) {
        mal(num, "parentesis sin cerrar");
    }
    else if (ultimo == ';' || ultimo == '{' || ultimo == '}' || strncmp(l, "else", 4) == 0) {
        ok(num, "linea correcta");
    }
    else {
        mal(num, "falta ';' al final de la linea");
    }
}

int main() {
    char ruta[300], linea[256];
    char *home = getenv("HOME");               // carpeta personal, ej: /home/maxim
    int num = 0;

    if (home == NULL) {
        printf("No se encontro la variable HOME\n");
        return 1;
    }
    snprintf(ruta, sizeof(ruta), "%s/%s", home, ARCHIVO);   // /home/maxim/Descargas/ejemplo.txt

    FILE *f = fopen(ruta, "r");
    if (f == NULL) {
        printf("No se pudo abrir el archivo: %s\n", ruta);
        return 1;
    }
    printf("Leyendo: %s\n\n", ruta);

    while (fgets(linea, sizeof(linea), f)) {
        num++;
        linea[strcspn(linea, "\r\n")] = '\0';

        char *l = linea;                       // quitar espacios del inicio
        while (*l == ' ' || *l == '\t') l++;
        if (*l == '\0' || strncmp(l, "//", 2) == 0 || strncmp(l, "/*", 2) == 0) continue;

        int len = strlen(l);
        abre = 0; cierra = 0; comillas = 0;    // reiniciar los contadores de la linea
        for (int i = 0; i < len; i++) {        // contar simbolos
            if (l[i] == '"') comillas++;
            if (l[i] == '(') abre++;
            if (l[i] == ')') cierra++;
            if (l[i] == '{') llaves++;
            if (l[i] == '}') llaves--;
        }

        strcpy(actual, l);                     // guardarla para mostrarla si hay error
        revisar_linea(l, num);
    }
    fclose(f);

    actual[0] = '\0';
    if (llaves != 0) mal(num, "las llaves { } no estan balanceadas");

    printf("\nLineas leidas: %d | Correctas: %d | Errores: %d\n", num, total_ok, total_error);
    return total_error == 0 ? 0 : 1;
}