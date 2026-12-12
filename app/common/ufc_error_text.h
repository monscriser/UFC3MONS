#pragma once
// Error messages thrown in a single language, shown in the launcher's language.
// Lookup is by prefix, so a message with a detail after the fixed text keeps that detail.
#include <string>
#include <string_view>

namespace ufc {
struct ErrorTranslation { const char* pt; const char* en; const char* es; };

inline constexpr ErrorTranslation kErrorTranslations[] = {
  // Preferences
  {"Pasta de preferências do usuário indisponível.", "The user preferences folder is unavailable.", "La carpeta de preferencias del usuario no está disponible."},
  {"Cópia de saves P11 incompleta. Preserve esta pasta e verifique antes de continuar.", "The P11 saves copy is incomplete. Keep this folder and check it before continuing.", "La copia de partidas P11 está incompleta. Conserva esta carpeta y revísala antes de continuar."},
  {"Não foi possível salvar as preferências.", "Could not save the preferences.", "No se pudieron guardar las preferencias."},
  {"Não foi possível concluir o arquivo de preferências.", "Could not finish the preferences file.", "No se pudo completar el archivo de preferencias."},
  {"A ISO escolhida não foi encontrada.", "The chosen ISO was not found.", "No se encontró la ISO elegida."},
  {"Escolha a pasta que contem default.xex.", "Choose the folder that contains default.xex.", "Elige la carpeta que contiene default.xex."},
  {"Este default.xex não corresponde ao UFC3 Original ou Reborn suportado.", "This default.xex does not match the supported UFC3 Original or Reborn.", "Este default.xex no corresponde al UFC3 Original o Reborn compatible."},
  {"Reabra o launcher após corrigir o arquivo de preferências.", "Reopen the launcher after fixing the preferences file.", "Vuelve a abrir el launcher después de corregir el archivo de preferencias."},
  {"As preferências mudaram no disco. Reabra o launcher antes de salvar.", "The preferences changed on disk. Reopen the launcher before saving.", "Las preferencias cambiaron en el disco. Vuelve a abrir el launcher antes de guardar."},
  {"Versão do esquema de preferências duplicada.", "Duplicate preferences schema version.", "Versión del esquema de preferencias duplicada."},
  {"Versão do esquema de preferências inválida.", "Invalid preferences schema version.", "Versión del esquema de preferencias no válida."},
  {"Estas preferências exigem uma versão mais nova do UFC3MONS.", "These preferences need a newer version of UFC3MONS.", "Estas preferencias requieren una versión más nueva de UFC3MONS."},
  {"Migração do esquema de preferências indisponível.", "Preferences schema migration is unavailable.", "La migración del esquema de preferencias no está disponible."},
  {"Não foi possível ler o arquivo de preferências.", "Could not read the preferences file.", "No se pudo leer el archivo de preferencias."},
  {"Não foi possível abrir o arquivo de preferências.", "Could not open the preferences file.", "No se pudo abrir el archivo de preferencias."},
  {"Leitura incompleta do arquivo de preferências.", "The preferences file was read incompletely.", "Lectura incompleta del archivo de preferencias."},
  {"Não foi possível bloquear as preferências para gravação.", "Could not lock the preferences for writing.", "No se pudieron bloquear las preferencias para escribir."},
  {"Não foi possível preparar a gravação das preferências.", "Could not prepare to write the preferences.", "No se pudo preparar la escritura de las preferencias."},
  {"Não foi possível gravar as preferências temporárias.", "Could not write the temporary preferences.", "No se pudieron escribir las preferencias temporales."},
  {"Não foi possível concluir a gravação das preferências.", "Could not finish writing the preferences.", "No se pudo completar la escritura de las preferencias."},
  // Shader cache
  {"Caminho de shaders deve ser absoluto.", "The shader path must be absolute.", "La ruta de shaders debe ser absoluta."},
  {"Limpeza cancelada: link ou juncao no caminho de shaders.", "Cleanup cancelled: a link or junction is in the shader path.", "Limpieza cancelada: hay un enlace o unión en la ruta de shaders."},
  {"Feche o jogo antes de limpar os shaders.", "Close the game before clearing the shaders.", "Cierra el juego antes de borrar los shaders."},
  {"Nao foi possivel verificar a sessao do jogo.", "Could not check the game session.", "No se pudo comprobar la sesión del juego."},
  {"Alvo de shaders invalido.", "Invalid shader target.", "Destino de shaders no válido."},
  {"Alvo de shaders nao e uma pasta.", "The shader target is not a folder.", "El destino de shaders no es una carpeta."},
  // Preserved files
  {"Arquivo fora da pasta de dados do jogo.", "The file is outside the game's data folder.", "El archivo está fuera de la carpeta de datos del juego."},
  {"Caminho de preservacao invalido.", "Invalid preservation path.", "Ruta de conservación no válida."},
  {"Destino de preservacao ja existe.", "The preservation destination already exists.", "El destino de conservación ya existe."},
  // Steam
  {"Arquivo da Steam incompleto.", "The Steam file is incomplete.", "El archivo de Steam está incompleto."},
  {"Arquivo da Steam invalido.", "Invalid Steam file.", "Archivo de Steam no válido."},
  {"Formato de atalhos da Steam nao suportado. Nenhum arquivo foi alterado.", "Unsupported Steam shortcuts format. No file was changed.", "Formato de accesos de Steam no compatible. No se cambió ningún archivo."},
  {"Arquivo da Steam sem terminador.", "The Steam file has no terminator.", "El archivo de Steam no tiene terminador."},
  {"Feche a Steam completamente e clique novamente. A Steam aberta pode sobrescrever os atalhos.", "Close Steam completely and click again. An open Steam can overwrite the shortcuts.", "Cierra Steam por completo y vuelve a hacer clic. Steam abierto puede sobrescribir los accesos."},
  {"Selecione a pasta config da sua conta dentro de Steam/userdata.", "Select your account's config folder inside Steam/userdata.", "Selecciona la carpeta config de tu cuenta dentro de Steam/userdata."},
  {"Arquivo de atalhos simbolico nao suportado.", "A symbolic-link shortcuts file is not supported.", "No se admite un archivo de accesos que sea enlace simbólico."},
  {"Arquivo de atalhos muito grande.", "The shortcuts file is too large.", "El archivo de accesos es demasiado grande."},
  {"Dados extras no arquivo da Steam; nada foi alterado.", "Extra data in the Steam file; nothing was changed.", "Datos de más en el archivo de Steam; no se cambió nada."},
  {"Arquivo da Steam nao contem atalhos.", "The Steam file has no shortcuts.", "El archivo de Steam no contiene accesos."},
  {"Executavel do jogo nao encontrado.", "Game executable not found.", "No se encontró el ejecutable del juego."},
  {"Nao foi possivel salvar o atalho.", "Could not save the shortcut.", "No se pudo guardar el acceso."},
  {"Nao foi possivel atualizar os atalhos da Steam.", "Could not update the Steam shortcuts.", "No se pudieron actualizar los accesos de Steam."},
  // ISO
  {"ISO: intervalo de leitura invalido.", "ISO: invalid read range.", "ISO: intervalo de lectura no válido."},
  {"ISO: arvore de diretorios invalida.", "ISO: invalid directory tree.", "ISO: árbol de carpetas no válido."},
  {"ISO: entrada de diretorio invalida.", "ISO: invalid directory entry.", "ISO: entrada de carpeta no válida."},
  {"ISO: nome de arquivo inseguro.", "ISO: unsafe file name.", "ISO: nombre de archivo inseguro."},
  {"ISO: arquivo fora da imagem.", "ISO: file outside the image.", "ISO: archivo fuera de la imagen."},
  {"Não foi possível abrir a ISO.", "Could not open the ISO.", "No se pudo abrir la ISO."},
  {"A imagem não é uma ISO Xbox 360 reconhecida.", "The image is not a recognized Xbox 360 ISO.", "La imagen no es una ISO de Xbox 360 reconocida."},
  {"Preparação recusou substituir arquivo existente.", "Preparation refused to replace an existing file.", "La preparación no reemplazó un archivo existente."},
  {"Não foi possível criar arquivo preparado.", "Could not create a prepared file.", "No se pudo crear un archivo preparado."},
  {"ISO: leitura incompleta durante preparação.", "ISO: incomplete read during preparation.", "ISO: lectura incompleta durante la preparación."},
  {"Sem espaço ou erro ao preparar arquivos.", "Out of space or an error while preparing files.", "Sin espacio o error al preparar los archivos."},
  {"Falha ao concluir arquivo preparado.", "Could not finish a prepared file.", "No se pudo completar un archivo preparado."},
  {"ISO sem default.xex na raiz.", "The ISO has no default.xex at its root.", "La ISO no tiene default.xex en la raíz."},
  {"Escolha o arquivo ISO.", "Choose the ISO file.", "Elige el archivo ISO."},
  {"Esta ISO não corresponde ao UFC3 Original suportado. Nada foi alterado.", "This ISO does not match the supported UFC3 Original. Nothing was changed.", "Esta ISO no corresponde al UFC3 Original compatible. No se cambió nada."},
  {"Arquivos preparados incompletos. Mova a pasta preparada para a Lixeira antes de preparar de novo.", "The prepared files are incomplete. Move the prepared folder to the Recycle Bin before preparing again.", "Los archivos preparados están incompletos. Mueve la carpeta preparada a la Papelera antes de preparar de nuevo."},
  {"A pasta preparada já existe e não corresponde a esta ISO. Nenhum arquivo foi substituído.", "The prepared folder already exists and does not match this ISO. No file was replaced.", "La carpeta preparada ya existe y no corresponde a esta ISO. No se reemplazó ningún archivo."},
  {"Espaço insuficiente para preparar a ISO (cerca de 7 GB).", "Not enough space to prepare the ISO (about 7 GB).", "Espacio insuficiente para preparar la ISO (unos 7 GB)."},
  {"Não foi possível criar a pasta de preparação.", "Could not create the preparation folder.", "No se pudo crear la carpeta de preparación."},
  {"Esta ISO não corresponde ao UFC3 Original suportado. Pasta parcial preservada.", "This ISO does not match the supported UFC3 Original. The partial folder was kept.", "Esta ISO no corresponde al UFC3 Original compatible. Se conservó la carpeta parcial."},
  // Game session
  {"Já existe uma partida aberta por este launcher.", "This launcher already has a game open.", "Este launcher ya tiene una partida abierta."},
  {"Processador incompatível / Incompatible processor: ", "Incompatible processor: ", "Procesador incompatible: "},
  {"O executável nativo não acompanha este launcher. Extraia o pacote completo.", "The native executable is missing from this launcher. Extract the full package.", "El ejecutable nativo no acompaña a este launcher. Extrae el paquete completo."},
  {"Arquivo ausente na pasta data: ", "File missing from the data folder: ", "Falta un archivo en la carpeta data: "},
  {"Vulkan Native indisponível: ", "Vulkan Native unavailable: ", "Vulkan Native no disponible: "},
  {"Outra sessão está usando esta instalação. Feche-a antes de jogar.", "Another session is using this installation. Close it before playing.", "Otra sesión está usando esta instalación. Ciérrala antes de jugar."},
  {"Outra sessão está usando esta instalação.", "Another session is using this installation.", "Otra sesión está usando esta instalación."},
  {"Não foi possível preparar a saída do jogo.", "Could not prepare the game's output.", "No se pudo preparar la salida del juego."},
  {"O Windows não conseguiu iniciar o jogo.", "Windows could not start the game.", "Windows no pudo iniciar el juego."},
  {"Não foi possível iniciar o jogo Linux: ", "Could not start the Linux game: ", "No se pudo iniciar el juego de Linux: "},
  {"Não foi possível salvar os ícones dos botões.", "Could not save the button icons.", "No se pudieron guardar los iconos de los botones."},
  // Language tables
  {"Tabela de idioma incompleta.", "Incomplete language table.", "Tabla de idioma incompleta."},
  {"Formato YTX de idioma nao reconhecido.", "Unrecognized YTX language format.", "Formato YTX de idioma no reconocido."},
  {"Tabela do elenco Reborn nao encontrada.", "Reborn roster table not found.", "No se encontró la tabla del plantel Reborn."},
  {"Grupo de traducao ausente.", "Translation group missing.", "Falta un grupo de traducción."},
  {"Falha ao verificar os textos preservados.", "Could not verify the preserved texts.", "No se pudieron verificar los textos conservados."},
  {"Grupo de nomes das arenas do Reborn ausente.", "Reborn arena name group missing.", "Falta el grupo de nombres de arenas del Reborn."},
  {"Nome de arena do Reborn ausente.", "Reborn arena name missing.", "Falta un nombre de arena del Reborn."},
  {"Falha ao verificar os textos do Reborn.", "Could not verify the Reborn texts.", "No se pudieron verificar los textos del Reborn."},
  {"Falha ao verificar o nome do árbitro.", "Could not verify the referee's name.", "No se pudo verificar el nombre del árbitro."},
  {"Grupo da tradução PT-BR ausente.", "PT-BR translation group missing.", "Falta el grupo de la traducción PT-BR."},
  {"Rótulo da tradução PT-BR ausente.", "PT-BR translation label missing.", "Falta una etiqueta de la traducción PT-BR."},
  {"Falha ao verificar os rótulos PT-BR.", "Could not verify the PT-BR labels.", "No se pudieron verificar las etiquetas PT-BR."},
  // Mods (thrown in English only)
  {"Mod invalido.", "Invalid mod.", "Mod no válido."},
  // Updater
  {"Atualizações gerenciadas pelo RecompLauncher.", "Updates are managed by RecompLauncher.", "Las actualizaciones las gestiona RecompLauncher."},
  {"O ajudante de atualização não está nesta instalação.", "Update helper is missing from this installation.", "El asistente de actualización no está en esta instalación."},
  {"Abra o AppImage instalado para usar o atualizador.", "Open the installed AppImage to use the updater.", "Abre el AppImage instalado para usar el actualizador."},
  {"O ambiente de atualização incluído não está disponível.", "The bundled update runtime is unavailable.", "El entorno de actualización incluido no está disponible."},
  {"Não foi possível abrir o console do atualizador.", "Could not open the updater console.", "No se pudo abrir la consola del actualizador."},
  {"Nenhum terminal disponível para o atualizador.", "No desktop terminal is available for the updater.", "No hay un terminal disponible para el actualizador."},
  {"Não foi possível iniciar o download.", "Could not start the download.", "No se pudo iniciar la descarga."},
  {"Não foi possível procurar atualizações.", "Could not check for updates.", "No se pudieron buscar actualizaciones."},
  // Diagnostic report
  {"Escolha uma pasta de destino existente.", "Choose an existing destination folder.", "Elige una carpeta de destino existente."},
  {"Versão de diagnóstico inválida.", "Invalid diagnostic version.", "Versión de diagnóstico no válida."},
  {"Sem espaço para o relatório.", "Not enough space for the report.", "No hay espacio para el informe."},
  {"Não foi possível preparar o relatório.", "Cannot prepare the report.", "No se pudo preparar el informe."},
  {"A verificação do relatório falhou.", "Report verification failed.", "La verificación del informe falló."},
  {"Não foi possível publicar o relatório no destino escolhido.", "Cannot publish the report at the selected destination.", "No se pudo publicar el informe en el destino elegido."},
  {"Relatórios demais com o mesmo horário.", "Too many reports with the same timestamp.", "Demasiados informes con la misma hora."},
};

// Shows `message` in language 0 (PT), 1 (EN) or 2 (ES) when it starts with a known text.
inline std::string ErrorText(const std::string& message, int language) {
  for (const auto& entry : kErrorTranslations) {
    for (const char* known : {entry.pt, entry.en}) {
      const std::string_view key(known);
      if (message.starts_with(key)) {
        const char* chosen = language == 2 ? entry.es : language == 1 ? entry.en : entry.pt;
        return std::string(chosen) + message.substr(key.size());
      }
    }
  }
  return message;
}
}  // namespace ufc
