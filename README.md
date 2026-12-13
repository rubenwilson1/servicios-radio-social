# Servicios de Radio Social

Prototipo Windows en C++ y wxWidgets. Integra el sitio oficial de WhatsApp Web con Microsoft Edge WebView2 y un marco nativo. No es un producto de WhatsApp ni de Meta.

En la compilación de prueba, abre **Cuentas > Añadir cuenta de WhatsApp** para crear otra sesión, aunque sea de la misma red. Solo asigna un nombre al perfil. La vinculación del teléfono se hace en la página oficial. **Cuentas > Cambiar de cuenta** cambia la sesión activa; solo se muestra una a la vez. Los datos del navegador permanecen en carpetas locales distintas. La aplicación no carga scripts personalizados en WhatsApp ni envía mensajes sola.

Usa **Ir a WhatsApp** o el menú **Red** para entrar al contenido. No des por probados estados, llamadas ni navegación NVDA hasta hacer las pruebas de `tests/aceptacion.md`. La opción de abrir WhatsApp Web en el navegador usa la sesión de ese navegador, no la del perfil de la app.

El código propio está sujeto a `LICENSE.txt`. wxWidgets y Microsoft Edge WebView2 conservan sus licencias.

Desde 0.1.1, la aplicación comprueba actualizaciones al abrirse y desde **Ayuda > Buscar actualizaciones** (Ctrl+Alt+U). Solo consulta las versiones estables de `ServiciosRadioSocial-Updates`, verifica el tamaño y el SHA-256 del instalador y pregunta antes de descargarlo y abrirlo. La primera instalación con actualizador se hace manualmente. Cada instalación mantiene las carpetas locales de perfiles.
