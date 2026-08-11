// Main de prueba del problema. El alumno NO lo ve ni lo entrega: viaja dentro
// del zip del executable y el wrapper lo compila contra el header que él envió.
//
// Plantilla de ejemplo: reemplazar por el tester real del problema.
// Lo único que tiene que calzar es el nombre del #include con la variable
// HEADER del script 'run'.

#include "Mivector.hpp"

#include <iostream>
#include <string>

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    // Protocolo del ejemplo: un comando por línea.
    //   push <n>   agrega n al final
    //   pop        saca el último
    //   size       imprime el tamaño
    //   get <i>    imprime el elemento en la posición i
    MiVector v;
    std::string cmd;

    while (std::cin >> cmd) {
        if (cmd == "push") {
            int x;
            std::cin >> x;
            v.push_back(x);
        } else if (cmd == "pop") {
            v.pop_back();
        } else if (cmd == "size") {
            std::cout << v.size() << '\n';
        } else if (cmd == "get") {
            std::size_t i;
            std::cin >> i;
            std::cout << v[i] << '\n';
        }
    }

    return 0;
}
