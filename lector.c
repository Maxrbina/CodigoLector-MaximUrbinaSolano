#include <stdio.h>
#include <stdlib.h>   // getenv
#include <string.h>

// Archivo a revisar. Se busca dentro de la carpeta HOME del usuario que ejecuta el programa
// (en Linux en ingles seria "Downloads/ejemplo.txt")
#define ARCHIVO "Descargas/ejemplo.txt"

int total_ok = 0, total_error = 0;                    // contadores del resumen
int llaves = 0;                                      // llaves { abiertas en todo el archivo
int abre = 0, cierra = 0, comillas = 0;              // simbolos de la linea actual
char actual[256];                                    // la linea actual (para mostrarla si hay error)
int en_comentario = 0;   // 1 si estamos dentro de un /* ... */

// revisa que la linea empiece con la palabra (ej. "if" seguido de espacio o '(')
int empieza(char *l, char *palabra) {
    int n = strlen(palabra);
    return strncmp(l, palabra, n) == 0 && (l[n] == ' ' || l[n] == '(');
}

// ayuda: l[i] es una comilla simple ('). Devuelve la posicion donde se cierra ('a', '\n', '"')
int fin_caracter(char *l, int i) {
    i++;
    while (l[i] != '\0' && l[i] != '\'') {
        if (l[i] == '\\' && l[i + 1] != '\0') i++;
        i++;
    }
    return i;
}

// quita espacios y comentarios de la linea. Devuelve 1 si quedo un texto sin cerrar
int limpiar(char *linea) {
    char nueva[256];
    int j = 0, en_texto = 0;

    for (int i = 0; linea[i] != '\0'; i++) {
        if (en_comentario) {                       // dentro de /* ... */
            if (linea[i] == '*' && linea[i + 1] == '/') {
                en_comentario = 0;
                i++;
            }
            continue;
        }
        if (en_texto) {                            // dentro de "..."
            nueva[j++] = linea[i];
            if (linea[i] == '\\' && linea[i + 1] != '\0') nueva[j++] = linea[++i];
            else if (linea[i] == '"') en_texto = 0;
            continue;
        }
        if (linea[i] == '/' && linea[i + 1] == '/') break;     // comentario //
        if (linea[i] == '/' && linea[i + 1] == '*') {          // empieza /* ... */
            en_comentario = 1;
            i++;
            continue;
        }
        if (linea[i] == '\'') {                    // un caracter como 'a' o '"'
            int fin = fin_caracter(linea, i);
            while (i <= fin && linea[i] != '\0') nueva[j++] = linea[i++];
            i--;
            continue;
        }
        if (linea[i] == '"') en_texto = 1;
        nueva[j++] = linea[i];
    }
    nueva[j] = '\0';

    while (j > 0 && (nueva[j - 1] == ' ' || nueva[j - 1] == '\t')) nueva[--j] = '\0';   // espacios del final
    int k = 0;
    while (nueva[k] == ' ' || nueva[k] == '\t') k++;                                     // espacios del inicio
    strcpy(linea, nueva + k);
    return en_texto;
}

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

// cuenta comillas, parentesis y llaves de la linea (sin contar lo que esta dentro de comillas)
// los parentesis se comparan linea por linea (abre contra cierra); las llaves en todo el archivo
void contar(char *l, int num) {
    int en_texto = 0;
    for (int i = 0; l[i] != '\0'; i++) {
        if (en_texto) {
            if (l[i] == '\\' && l[i + 1] != '\0') i++;
            else if (l[i] == '"') {
                en_texto = 0;
                comillas++;
            }
            continue;
        }
        if (l[i] == '\'') {
            i = fin_caracter(l, i);
            if (l[i] == '\0') break;
            continue;
        }
        if (l[i] == '"') {
            en_texto = 1;
            comillas++;
        }
        else if (l[i] == '(') {
            abre++;
        }
        else if (l[i] == ')') {
            cierra++;
        }
        else if (l[i] == '{') {
            llaves++;
        }
        else if (l[i] == '}') {
            llaves--;
            if (llaves < 0) {
                mal(num, "'}' de mas: no hay '{' que abrir");
                llaves = 0;
            }
        }
    }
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

// funciones que el programa conoce (si usas una tuya, agregala aqui)
char *conocidas[] = {"printf", "scanf", "puts", "gets", "fgets", "getchar", "putchar",
                     "strlen", "strcpy", "strcmp", "strcat", "fopen", "fclose",
                     "malloc", "free", "exit", "rand", "srand", "abs", "sqrt", "pow", NULL};

int conocida(char *nombre) {
    for (int k = 0; conocidas[k] != NULL; k++)
        if (strcmp(nombre, conocidas[k]) == 0) return 1;
    return 0;
}

//  revisar_llamada() tambien revisa scanf (&) 
// revisa printf(...) y scanf(...): comillas, % y argumentos
void revisar_llamada(char *l, int num, char *nombre) {
    char texto[200];
    int i = strlen(nombre);
    int especif = 0, args = 0;
    // >>> NUEVO (scanf)
    int es_scanf = strcmp(nombre, "scanf") == 0;
    char tipos_f[20];                       // guarda el tipo de cada % (d, s, f ...)
    // <<< fin de lo nuevo

    while (l[i] == ' ') i++;
    if (l[i] != '(') {
        sprintf(texto, "falta '(' despues de %s", nombre);
        mal(num, texto);
        return;
    }
    i++;
    while (l[i] == ' ') i++;
    if (l[i] != '"') {
        sprintf(texto, "%s debe empezar con un texto entre comillas", nombre);
        mal(num, texto);
        return;
    }
    i++;

    // recorrer el texto contando los % (%d, %s, %f ...)
    while (l[i] != '\0' && l[i] != '"') {
        if (l[i] == '\\') {                 // salto como \n, \t o \"
            i++;
            if (l[i] != '\0') i++;
            continue;
        }
        if (l[i] == '%') {
            i++;
            if (l[i] == '%') {              // %% es un % normal
                i++;
                continue;
            }
            while (l[i] != '\0' && strchr("0123456789.-+ lh", l[i]) != NULL) i++;
            if (l[i] != '\0' && strchr("dicufsxXp", l[i]) != NULL) {
    // >>> NUEVO (scanf)
                if (especif < 20) tipos_f[especif] = l[i];
    // <<< fin de lo nuevo
                especif++;
                i++;
            } else {
                sprintf(texto, "especificador de formato invalido despues de '%%' en %s", nombre);
                mal(num, texto);
                return;
            }
            continue;
        }
        i++;
    }
    if (l[i] != '"') {
        sprintf(texto, "falta la comilla de cierre del texto en %s", nombre);
        mal(num, texto);
        return;
    }
    i++;
    while (l[i] == ' ') i++;

    // contar los argumentos que van despues de las comas
    if (l[i] == ',') {
        int prof = 0, en_texto = 0, inicio = 1;
        args = 1;
        i++;
        while (l[i] != '\0') {
            char c = l[i];
            if (en_texto) {
                if (c == '\\' && l[i + 1] != '\0') i++;
                else if (c == '"') en_texto = 0;
                i++;
                continue;
            }
            if (inicio && c != ' ') {       // c es la primera letra de un argumento
                inicio = 0;
    // >>> NUEVO (scanf)
                if (es_scanf && args <= especif && args <= 20 && tipos_f[args - 1] != 's' && c != '&') {
                    sprintf(texto, "scanf: al argumento %d le falta el & (ej. &variable)", args);
                    mal(num, texto);
                    return;
                }
    // <<< fin de lo nuevo
            }
            if (c == '\'') {
                i = fin_caracter(l, i);
                if (l[i] == '\0') break;
            }
            else if (c == '"') en_texto = 1;
            else if (c == '(') prof++;
            else if (c == ')') {
                if (prof == 0) break;
                prof--;
            }
            else if (c == ',' && prof == 0) {
                args++;
                inicio = 1;
            }
            i++;
        }
        if (inicio) {
            sprintf(texto, "falta un argumento despues de la coma en %s", nombre);
            mal(num, texto);
            return;
        }
    } else if (l[i] != ')') {
        sprintf(texto, "despues del texto se esperaba ',' o ')' en %s", nombre);
        mal(num, texto);
        return;
    }

    if (l[i] != ')') {
        sprintf(texto, "falta ')' de cierre en %s", nombre);
        mal(num, texto);
        return;
    }
    i++;
    while (l[i] == ' ') i++;
    if (l[i] != ';') {
        sprintf(texto, "falta ';' al final del %s", nombre);
        mal(num, texto);
    } else if (especif != args) {
        sprintf(texto, "%s tiene %d especificador(es) de formato pero %d argumento(s)", nombre, especif, args);
        mal(num, texto);
    } else {
        sprintf(texto, "%s correcto: comillas, formato, argumentos, ')' y ';'", nombre);
        ok(num, texto);
    }
}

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
        revisar_llamada(l, num, "printf");
    }
    //
    else if (empieza(l, "scanf")) {
        revisar_llamada(l, num, "scanf");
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

        int abierta = limpiar(linea);          // quita espacios y comentarios (// y /* */)
        char *l = linea;
        if (*l == '\0') continue;              // linea vacia o solo comentario

        strcpy(actual, l);                     // guardarla para mostrarla si hay error
        abre = 0; cierra = 0; comillas = 0;    // reiniciar los contadores de la linea
        contar(l, num);                        // cuenta ( ) { } y comillas (sin lo que va entre comillas)
        if (abierta) mal(num, "texto sin cerrar (falta la comilla \")");
        else revisar_linea(l, num);
    }
    fclose(f);

    actual[0] = '\0';
    if (en_comentario) mal(num, "comentario /* ... */ sin cerrar");
    if (llaves != 0) mal(num, "las llaves { } no estan balanceadas");

    printf("\nLineas leidas: %d | Correctas: %d | Errores: %d\n", num, total_ok, total_error);
    return total_error == 0 ? 0 : 1;
}