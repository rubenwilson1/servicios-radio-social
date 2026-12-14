# Servicios de Radio Social

Demostración local para Windows en C++ y wxWidgets, sin navegador integrado. Las cuentas Personal y Radio y sus conversaciones son ficticias. No pide teléfono, no se vincula a WhatsApp, no envía mensajes y no hace llamadas ni muestra estados reales.

- F6 cambia el foco al selector de cuenta.
- F7 va a la lista de chats, F8 a la búsqueda, F9 al cuadro de mensaje y F11 al historial.
- El menú **Ir a** ofrece los mismos destinos. Los borradores de la demostración se conservan al cambiar de chat o cuenta hasta cerrar el programa.
- **Ayuda > Buscar actualizaciones** verifica el feed propio y pide confirmación antes de instalar. No se ha publicado una versión estable de este prototipo.

El código de Servicios de Radio Social se distribuye según `LICENSE.txt`. Las dependencias conservan sus licencias.

Al minimizar, la ventana se oculta sin icono en la bandeja ni en la barra de tareas. Vuelve a abrir el mismo acceso del escritorio o del menú Inicio para recuperar la ventana. **Archivo > Salir** sí cierra la aplicación.

En el historial, selecciona un mensaje y pulsa Menú o Mayús+F10 para mostrar sus opciones. Las opciones son ilustrativas, varían según el tipo, autor y estado del mensaje y no ejecutan acciones externas.
