# geotv

[English](README.md) | **Spanish**

Juega Geometry Dash en tu Android TV con el control de la tele o un gamepad. Un mod de [Geode](https://geode-sdk.org) creado por **savxy**.

## Funciones

- Puntero en pantalla para usar los menús sin pantalla táctil
- Modo desplazamiento para listas de niveles y páginas largas
- Modo plataforma: salta con el botón 8
- Salta, muévete y pausa con tu control o gamepad
- Ajustes y mensajes en español o inglés
- Asigna tu propio botón OK si el mod no lo reconoce

## Controles

| Botón | En los menús | Jugando |
| --- | --- | --- |
| Arriba | Sube el puntero | Saltar |
| Abajo | Baja el puntero | Pausa |
| Izquierda / Derecha | Mueve el puntero | Moverse (niveles de plataforma) |
| OK / A | Clic | Saltar |
| Start (gamepad) | Sin acción | Pausa |
| Atrás | Función normal del juego | Función normal del juego |

- **Modo desplazamiento:** mantén OK medio segundo (el puntero se pone azul). Las flechas desplazan hacia arriba, abajo, izquierda y derecha. Pulsa OK para volver al puntero.
- **Modo plataforma:** mantén el 8 medio segundo (el puntero se ve verde oscuro en los menús). Jugando, el 8 salta y las flechas izquierda y derecha te mueven. Mantén el 8 en un menú o en la pausa para desactivarlo.
- **Arrastrar:** mantén OK y usa las flechas (solo si tu control puede enviar ambos a la vez).
- **¿No funciona OK?** Mantenlo 1 segundo y suéltalo. El mod lo guarda como tu botón OK.

## Requisitos

- Android TV (32 o 64 bits)
- Tu propia copia de Geometry Dash 2.2091
- [Geode Android Launcher](https://github.com/geode-sdk/android-launcher) con Geode 6.0.0 o superior

## Instalación

1. Consigue el archivo `.geode`.
2. Cópialo en `Android/media/com.geode.launcher/game/geode/mods` en tu TV.
3. Reinicia el juego desde Geode Launcher.

## Compilación

Sube este repositorio a GitHub. El flujo incluido (`.github/workflows/build.yml`) compila el mod para Android32 y Android64. Descarga el artefacto **Build Output** desde la pestaña **Actions**.

## Ajustes

- **Velocidad del cursor:** distancia por pulsación, de 5 a 60. Por defecto: 20.
- **Idioma:** ES (por defecto) o EN para los nombres de los ajustes y los mensajes. Pulsa Apply después de cambiarlo.

## Solución de problemas

- **El juego va lento o se cierra:** muchos televisores tienen poca memoria. Activa Low Detail Mode en los niveles pesados.
- **Un botón no hace nada:** puede que tu control o el launcher no lo envíen al juego. Prueba otro botón o un gamepad.
