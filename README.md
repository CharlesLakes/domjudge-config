# Presentación: Tutorial de DOMjudge

Presentación técnica en formato **Marp** (Markdown → slides) que funciona como
tutorial práctico de [DOMjudge](https://www.domjudge.org/): desde el despliegue
con Docker hasta la operación de un concurso real (problemas, testcases,
usuarios y contraseñas).

## Objetivo

Que una persona que nunca ha usado DOMjudge pueda, siguiendo las slides:

1. Levantar un entorno funcional (domserver + judgehost) con Docker.
2. Crear un contest y publicarlo.
3. Empaquetar y subir un problema con sus testcases.
4. Crear equipos y usuarios, y entregarles credenciales.
5. Ver una submission ser juzgada de punta a punta.

**Audiencia:** profesores, ayudantes u organizadores de competencias de
programación con manejo básico de terminal y Docker. No se asume experiencia
previa con jueces automáticos.

**Formato esperado:** charla/taller de ~45–60 min, con demo en vivo.

## Conceptos de DOMjudge que la presentación debe cubrir

Vale la pena fijar el vocabulario temprano, porque casi toda la confusión
inicial viene de acá:

| Concepto | Qué es |
|---|---|
| **domserver** | Aplicación web (Symfony) + API + base de datos MariaDB/MySQL. Es donde entran jurado, equipos y admin. |
| **judgehost** | Worker que toma submissions de la cola y las compila/ejecuta en un entorno aislado. Se escala horizontalmente (N judgehosts). |
| **contest** | Ventana de tiempo con un conjunto de problemas. Tiene tiempos de *activate*, *start*, *freeze*, *end* y *unfreeze*. |
| **problem** | Enunciado + testcases + límites (tiempo/memoria) + configuración de validación. |
| **testcase** | Par de archivos `.in` / `.ans`. Pueden ser *sample* (visibles al equipo) o *secret*. |
| **team** | Entidad que compite y aparece en el scoreboard. |
| **user** | Cuenta de login. Se asocia a un team y a uno o más roles (`admin`, `jury`, `team`, `balloon`). Team ≠ user. |
| **language** | Lenguaje habilitado, con su script de compilación. |
| **executable** | Script empaquetado (compilador, validador, run script) que ejecuta el judgehost. |

## Estructura de la presentación (borrador)

```
1.  Portada + qué es DOMjudge y qué problema resuelve
2.  Arquitectura: domserver / judgehost / DB (diagrama)
3.  Requisitos previos (Docker, cgroups en el host)
4.  Despliegue: `docker compose` paso a paso (2 judgehosts por VM)
5.  Primer login: dónde sale la contraseña inicial de admin
6.  Verificar que el judgehost está conectado y "judging"
7.  Configuración mínima post-instalación (lenguajes, timezone)
8.  Crear un contest: shortname, tiempos, visibilidad
9.  Anatomía de un problem package (estructura de directorios)
10. Testcases: samples vs secret, límites, formato .in/.ans
11. Subir el problema (zip) y asociarlo al contest
12. Validación: default validator vs special/custom validator
13. Usuarios y teams: roles, categorías, afiliaciones
14. Contraseñas: asignación manual vs generación masiva
15. Demo: submission de prueba → veredicto (AC / WA / TLE / RTE / CE)
16. Scoreboard, freeze y unfreeze
17. Troubleshooting frecuente
18. Recursos y cierre
```

## Estructura del repositorio (objetivo)

```
.
├── README.md                 # este archivo (contexto del proyecto)
├── slides/
│   └── domjudge.md           # deck principal de Marp
├── themes/
│   └── custom.css            # tema Marp propio (opcional)
├── assets/
│   ├── img/                  # screenshots de la UI de DOMjudge
│   └── diagrams/             # diagramas de arquitectura
├── stack/                    # el despliegue real, no un entorno de juguete
│   ├── docker-compose.yml    # stack por VM: DB + domserver + 2 judgehosts
│   ├── .env.example          # JUDGEDAEMON_PASSWORD (una por instalación)
│   └── problems/
│       └── suma/             # problema de ejemplo, empaquetable a .zip
│           ├── problem.yaml
│           ├── domjudge-problem.ini
│           ├── problem_statement/
│           ├── data/
│           │   ├── sample/   # 1.in / 1.ans
│           │   └── secret/   # 2.in / 2.ans ...
│           └── submissions/
│               ├── accepted/
│               └── wrong_answer/
└── package.json              # scripts de build de Marp
```

## Marp: cómo trabajar el deck

Requiere Node.js. No hace falta instalar nada global:

```bash
# Preview con recarga en vivo
npx @marp-team/marp-cli --watch --server slides/

# Exportar
npx @marp-team/marp-cli slides/domjudge.md -o dist/domjudge.html
npx @marp-team/marp-cli slides/domjudge.md --pdf -o dist/domjudge.pdf
npx @marp-team/marp-cli slides/domjudge.md --allow-local-files --pdf
```

Para editar cómodamente: extensión **Marp for VS Code**.

Front-matter del deck:

```markdown
---
marp: true
theme: default
paginate: true
---
```

Separador de slides: `---` en una línea sola. Notas del presentador: comentarios
HTML (`<!-- nota -->`).

### Convenciones del deck

- **Español** en todo el contenido; se mantienen en inglés los términos propios
  de DOMjudge (`contest`, `judgehost`, `testcase`, `submission`, veredictos).
- Una idea por slide. Bloques de código de máximo ~12 líneas; si es más largo,
  vive en `stack/` y la slide muestra solo lo esencial.
- Todo comando que aparezca en una slide debe haber sido ejecutado y verificado
  contra el stack de `stack/` antes de quedar fijo.
- Cada screenshot indica la versión de DOMjudge con que fue tomado.

## Despliegue real: tres VMs

Una instalación independiente por ramo, cada una con 2 judgehosts en la misma
máquina:

| VM | Ramo |
|---|---|
| `pa-vm.inf.utfsm.cl` | Programación Avanzada |
| `ed-vm.inf.utfsm.cl` | Estructuras de Datos |
| `algoco-vm.inf.utfsm.cl` | Algoritmos y Complejidad |

`stack/docker-compose.yml` es el mismo archivo para las tres, sin cambios. Lo
único propio de cada máquina es `JUDGEDAEMON_PASSWORD` en `stack/.env`, que se
genera por instalación. No comparten DB ni contests.

Ese mismo archivo es el que se levanta en la demo en vivo de la charla: no hay
una versión "de juguete" y otra "de verdad", es el despliegue real corriendo en
otra máquina. Todo lo que se muestre en las slides es directamente aplicable.

## El stack

El stack se apoya en las imágenes oficiales de Docker Hub:
`domjudge/domserver` y `domjudge/judgehost`, más MariaDB.

Puntos sensibles a documentar explícitamente en las slides, porque son la
causa habitual de que "no funcione":

- El **judgehost necesita privilegios extra** en el contenedor y cgroups
  habilitados en el host (parámetros de kernel para memoria/swap accounting).
  En WSL2 esto tiene consideraciones particulares.
- La **contraseña inicial de admin** no se elige: la genera el domserver en el
  primer arranque y hay que leerla del contenedor.
- El judgehost se autentica contra el domserver con un usuario dedicado; si esa
  credencial no coincide, las submissions quedan en cola sin juzgarse para
  siempre y la UI no lo grita.
- Timezone: si no se configura, los tiempos del contest se ven corridos.

## Pendientes de verificar antes de fijar contenido

Estos detalles cambian entre versiones mayores de DOMjudge, así que se validan
contra la versión que fija `stack/docker-compose.yml` (fijar una versión y
anotarla acá):

- [ ] Versión exacta de DOMjudge a usar y tag de las imágenes Docker.
- [ ] Nombres de variables de entorno del `docker-compose.yml`.
- [ ] Ruta/comando exacto para leer la contraseña inicial de admin.
- [ ] Credenciales y variables para registrar el judgehost.
- [ ] Flujo actual de generación masiva de contraseñas en la UI de admin
      (y si sigue existiendo la exportación para repartir credenciales).
- [ ] Comando de consola para resetear la contraseña de un usuario.
- [ ] Formato de import de usuarios/teams (TSV/JSON) soportado.
- [ ] Comportamiento de cgroups en WSL2 vs Linux nativo.

## Recursos

- Documentación oficial: https://www.domjudge.org/docs/manual/
- Repositorio: https://github.com/DOMjudge/domjudge
- Imágenes Docker: https://hub.docker.com/u/domjudge
- `domjudge-packaging` (fuente de las imágenes oficiales):
  https://github.com/DOMjudge/domjudge-packaging
- Formato de problem package (Kattis / problemtools):
  https://www.kattis.com/problem-package-format/
- Marp: https://marp.app/
