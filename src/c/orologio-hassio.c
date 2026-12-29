#include <pebble.h>

#define KEY_SENSOR_VALUE 0
#define KEY_LIGHT_INDEX 1
#define KEY_LIGHT_NAME 2
#define KEY_LIGHT_STATE 3
#define KEY_LIGHT_ENTITY 4
#define KEY_TOGGLE_LIGHT 5
#define KEY_SENSOR_UNIT 6
#define KEY_SENSOR_NAME 7
#define KEY_CHAT_TEXT 8
#define KEY_CHAT_ACTIVE 9
#define KEY_SEND_CHAT 10
#define KEY_NICKNAME 11
#define KEY_LAUNCH_APP 12
#define KEY_MUSIC_TITLE 13
#define KEY_CONFIG_OPEN 14
#define KEY_GET_HISTORY 15
#define KEY_HISTORY_DATA 16 // Dati campionati per il grafico
#define KEY_GLOBAL_MAX 17   // Valore massimo assoluto del periodo
#define KEY_GLOBAL_MIN 18   // Valore minimo assoluto del periodo
#define KEY_CHAT_USER_COUNT 19
#define KEY_CHAT_USER_INDEX 20
#define KEY_CHAT_USER_NAME 21
 
static Window *s_window;
static Window *s_menu_window;
static TextLayer *s_light_name_layer;
static TextLayer *s_light_state_layer;
static TextLayer *s_light_index_layer;
static int s_current_light_index = 0;
static Window *s_music_window;
static Window *s_graph_window;
static Layer *s_graph_layer;
static TextLayer *s_graph_title_layer; // Combined MAX/MIN value
static TextLayer *s_graph_min_layer;   // Layer per il valore minimo

static int s_history_visual_min = 0;   // Valore minimo per la scala del grafico
static int s_history_visual_max = 100; // Valore massimo per la scala del grafico
static int s_history_duration_hours = 6; // Default 6 ore
static int s_history_data[40];
static int s_history_count = 0;

static TextLayer *s_countdown_layer;
static TextLayer *s_sensor_name_layer;
static char s_graph_max_str[128]; // Aumentato per 3 righe di testo
static char s_graph_min_str[64];  // Buffer per il valore minimo
static char s_unit_str[16] = "";  // Buffer per l'unità di misura
static Layer *s_chart_layer;
static int s_target_percent = 0;
static int s_start_percent = 0;
static int s_sensor_percent = 0;
static char s_sensor_value_str[32] = "Caricamento...";
static char s_sensor_name_str[64] = "";

static AppTimer *s_feedback_timer;
static AppTimer *s_auto_close_timer;
static AppTimer *s_gauge_anim_timer;

typedef struct {
  char name[32];
  char entity[64];
  char state[16];
} Light;

static Light s_lights[20];
static int s_num_lights = 0;

// --- Chat Window Variables ---
static Window *s_chat_window;
static ScrollLayer *s_chat_scroll_layer;
static GRect s_chat_bounds;
#define MAX_CHAT_MESSAGES 5
#define CHAT_FOOTER_H 22
#define CHAT_HEADER_H PBL_IF_ROUND_ELSE(58, 50)
// Stesso font per intestazione e messaggi (ha anche le lettere accentate)
// Stesso font del nome di luci e switch
#define CHAT_FONT_KEY FONT_KEY_BITHAM_42_BOLD
static TextLayer *s_chat_header_layer;
static TextLayer *s_chat_text_layer;
static TextLayer *s_chat_position_layer;
static char *s_chat_texts[MAX_CHAT_MESSAGES];
static GColor s_chat_colors[MAX_CHAT_MESSAGES];
static char s_chat_info[MAX_CHAT_MESSAGES][40]; // "da:mittente" oppure "a:destinatario"
static int s_chat_count = 0;
static int s_chat_index = 0;
#define MAX_CHAT_USERS 10
static char s_chat_users[MAX_CHAT_USERS][32];
static int s_chat_user_count = 0;
static int s_chat_users_received = 0;
static bool s_chat_users_loaded = false;
static char s_selected_chat_user[32] = "";
static Window *s_chat_user_window;
static MenuLayer *s_chat_user_menu_layer;
#if defined(PBL_MICROPHONE)
static DictationSession *s_dictation_session;
#endif
static char s_last_dictation[512];

// --- Canned Messages ---
static Window *s_canned_window;
static MenuLayer *s_canned_menu_layer;
static char *s_canned_messages[] = {
  "Dettatura", 
  "Sì", 
  "No", 
  "Arrivo", 
  "Ok", 
  "Grazie"
};
static char s_pebble_nickname[32] = "Pebble";

static void reset_auto_close_timer(void);
static void auto_close_callback(void *data);
static void canned_window_load(Window *window);
static void canned_window_unload(Window *window);

static void send_chat_active(bool active) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_uint8(iter, KEY_CHAT_ACTIVE, active ? 1 : 0);
    app_message_outbox_send();
  }
}

static GColor get_color_for_nickname(char *text) {
#if defined(PBL_COLOR)
  // Cerca l'ultima parentesi aperta e chiusa per trovare il nickname
  char *start = strrchr(text, '(');
  char *end = strrchr(text, ')');
  
  if (start && end && end > start) {
    uint32_t hash = 0;
    // Calcola un hash semplice basato sui caratteri del nickname
    for (char *p = start + 1; p < end; p++) {
      hash = hash * 31 + *p;
    }
    
    // Palette di colori chiari per garantire leggibilità con testo nero
    GColor colors[] = {
      GColorChromeYellow, GColorCeleste, GColorMintGreen, 
      GColorPastelYellow, GColorMelon, GColorRichBrilliantLavender, 
      GColorSunsetOrange, GColorPictonBlue
    };
    int num_colors = sizeof(colors) / sizeof(colors[0]);
    return colors[hash % num_colors];
  }
#endif
  return GColorWhite; // Colore di default se non trova nickname
}

// Mostra un solo messaggio a pieno schermo; at_end parte dal fondo del testo
static void show_chat_message(int index, bool at_end) {
  if (!s_chat_scroll_layer) return;

  const char *text = "Nessun messaggio";
  GColor color = GColorWhite;
  if (s_chat_count > 0) {
    s_chat_index = index;
    text = s_chat_texts[index];
    color = s_chat_colors[index];
  }

  GRect view = layer_get_frame(scroll_layer_get_layer(s_chat_scroll_layer));
  int margin = PBL_IF_ROUND_ELSE(20, 4);
  int width = view.size.w - 2 * margin;
  GRect box = GRect(0, 0, width, 2000);

  GFont font = fonts_get_system_font(CHAT_FONT_KEY);
  GSize size = graphics_text_layout_get_content_size(text, font, box,
      GTextOverflowModeWordWrap, GTextAlignmentCenter);

  // Centrato se ci sta, altrimenti parte dall'alto e si scorre
  int text_h = size.h + 14; // spazio per le discendenti
  int y = text_h < view.size.h ? (view.size.h - text_h) / 2 : PBL_IF_ROUND_ELSE(20, 0);
  int content_h = text_h < view.size.h ? view.size.h : text_h + 2 * y;

  window_set_background_color(s_chat_window, color);
  text_layer_set_font(s_chat_text_layer, font);
  text_layer_set_text(s_chat_text_layer, text);
  layer_set_frame(text_layer_get_layer(s_chat_text_layer), GRect(margin, y, width, text_h));
  scroll_layer_set_content_size(s_chat_scroll_layer, GSize(view.size.w, content_h));
  scroll_layer_set_content_offset(s_chat_scroll_layer,
      GPoint(0, at_end ? view.size.h - content_h : 0), false);

  static char position[16];
  if (s_chat_count > 0) {
    snprintf(position, sizeof(position), "%d/%d", s_chat_index + 1, s_chat_count);
  } else {
    position[0] = '\0';
  }
  text_layer_set_text(s_chat_position_layer, position);
  text_layer_set_text(s_chat_header_layer, s_chat_count > 0 ? s_chat_info[s_chat_index] : "");
}

// Il Bitham non ha le lettere accentate: "è" diventa "e'" (maiuscole e minuscole invariate)
static void replace_accents(char *text) {
  static const unsigned char codes[] = {
    0xA0, 0xA1, 0xA8, 0xA9, 0xAC, 0xAD, 0xB2, 0xB3, 0xB9, 0xBA,
    0x80, 0x81, 0x88, 0x89, 0x8C, 0x8D, 0x92, 0x93, 0x99, 0x9A };
  static const char letters[] = "aaeeiioouuAAEEIIOOUU";
  unsigned char *in = (unsigned char *)text;
  char *out = text;
  while (*in) {
    if (in[0] == 0xC3 && in[1]) {
      const unsigned char *found = memchr(codes, in[1], sizeof(codes));
      if (found) {
        *out++ = letters[found - codes];
        *out++ = '\'';
        in += 2;
        continue;
      }
    }
    if (in[0] == 0xE2 && in[1] == 0x80 && (in[2] == 0x98 || in[2] == 0x99)) {
      *out++ = '\''; // apostrofo tipografico
      in += 3;
      continue;
    }
    *out++ = (char)*in++;
  }
  *out = '\0';
}

static void add_chat_message(char *new_text) {
  if (!s_chat_scroll_layer) return;

  char own_user_prefix[34];
  snprintf(own_user_prefix, sizeof(own_user_prefix), "(%s)", s_pebble_nickname);
  size_t prefix_len = strlen(own_user_prefix);
  char nickname_suffix[36];
  snprintf(nickname_suffix, sizeof(nickname_suffix), "(%s)", s_pebble_nickname);
  size_t suffix_len = strlen(nickname_suffix);
  size_t new_len = strlen(new_text);

  // Formato: "(destinatario) testo (mittente)"
  bool for_me = strncmp(new_text, own_user_prefix, prefix_len) == 0;
  bool from_me = new_len >= suffix_len && strcmp(new_text + new_len - suffix_len, nickname_suffix) == 0;
  if (!for_me && !from_me) return;

  char *body = new_text;
  char *body_end = new_text + new_len;
  // Ignora spazi e a capo dopo l'ultima parentesi
  while (body_end > new_text && (body_end[-1] == ' ' || body_end[-1] == '\n' || body_end[-1] == '\r')) body_end--;
  char info[40] = "";
  if (for_me) {
    // In arrivo: il mittente e' tra parentesi in fondo
    body += prefix_len;
    char *open = strrchr(body, '(');
    if (open && body_end > open + 1 && body_end[-1] == ')') {
      snprintf(info, sizeof(info), "da:%.*s", (int)(body_end - open - 2), open + 1);
      body_end = open;
    }
  } else {
    // In partenza: il destinatario e' tra parentesi all'inizio
    char *close = strstr(new_text, ") ");
    if (new_text[0] == '(' && close) {
      snprintf(info, sizeof(info), "a:%.*s", (int)(close - new_text - 1), new_text + 1);
      body = close + 2;
    }
    body_end -= suffix_len;
  }
  while (body < body_end && *body == ' ') body++;
  while (body_end > body && body_end[-1] == ' ') body_end--;

  // Alloca memoria per il nuovo messaggio
  size_t len = body_end > body ? (size_t)(body_end - body) : 0;
  char *copy = malloc(len + 1);
  if (!copy) return;
  memcpy(copy, body, len);
  copy[len] = '\0';
  replace_accents(copy);
  replace_accents(info);

  // Se abbiamo raggiunto il limite, rimuovi il messaggio più vecchio
  if (s_chat_count >= MAX_CHAT_MESSAGES) {
    free(s_chat_texts[0]);
    for (int i = 0; i < s_chat_count - 1; i++) {
      s_chat_texts[i] = s_chat_texts[i+1];
      s_chat_colors[i] = s_chat_colors[i+1];
      memcpy(s_chat_info[i], s_chat_info[i+1], sizeof(s_chat_info[i]));
    }
    s_chat_count--;
  }

  s_chat_texts[s_chat_count] = copy;
  s_chat_colors[s_chat_count] = get_color_for_nickname(new_text);
  memcpy(s_chat_info[s_chat_count], info, sizeof(info));
  s_chat_count++;

  // Mostra subito l'ultimo arrivato
  show_chat_message(s_chat_count - 1, false);

  // Vibrazione all'arrivo di un nuovo messaggio
  vibes_short_pulse();
}

static void send_chat_message(const char *text) {
  snprintf(s_last_dictation, sizeof(s_last_dictation), "(%s) %s (%s)",
           s_selected_chat_user, text, s_pebble_nickname);
  add_chat_message(s_last_dictation);

  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_cstring(iter, KEY_SEND_CHAT, s_last_dictation);
    app_message_outbox_send();
  }
}

#if defined(PBL_MICROPHONE)
static void dictation_session_callback(DictationSession *session, DictationSessionStatus status, char *transcription, void *context) {
  if (status == DictationSessionStatusSuccess) {
    send_chat_message(transcription);
    
    // Se la finestra dei messaggi predefiniti è aperta, chiudila per mostrare la chat
    if (s_canned_window && window_stack_get_top_window() == s_canned_window) {
      window_stack_pop(true);
    }
  } else {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Dictation failed: %d", (int)status);
  }
}
#endif

// Su/Giu' scorrono il testo lungo; al bordo cambiano messaggio
static void chat_up_click_handler(ClickRecognizerRef recognizer, void *context) {
  GPoint offset = scroll_layer_get_content_offset(s_chat_scroll_layer);
  if (offset.y < 0) {
    offset.y += layer_get_frame(scroll_layer_get_layer(s_chat_scroll_layer)).size.h / 2;
    if (offset.y > 0) offset.y = 0;
    scroll_layer_set_content_offset(s_chat_scroll_layer, offset, false);
  } else if (s_chat_index > 0) {
    show_chat_message(s_chat_index - 1, true);
  }
}

static void chat_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  GPoint offset = scroll_layer_get_content_offset(s_chat_scroll_layer);
  int view_h = layer_get_frame(scroll_layer_get_layer(s_chat_scroll_layer)).size.h;
  int min_y = view_h - scroll_layer_get_content_size(s_chat_scroll_layer).h;
  if (offset.y > min_y) {
    offset.y -= view_h / 2;
    if (offset.y < min_y) offset.y = min_y;
    scroll_layer_set_content_offset(s_chat_scroll_layer, offset, false);
  } else if (s_chat_index < s_chat_count - 1) {
    show_chat_message(s_chat_index + 1, false);
  }
}

static uint16_t canned_menu_get_num_rows_callback(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return sizeof(s_canned_messages) / sizeof(s_canned_messages[0]);
}

static void canned_menu_draw_row_callback(GContext* ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  menu_cell_basic_draw(ctx, cell_layer, s_canned_messages[cell_index->row], NULL, NULL);
}

static void canned_menu_select_callback(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  int row = cell_index->row;
  
  if (row == 0) {
    // Dettatura
    #if defined(PBL_MICROPHONE)
    if (s_dictation_session) {
      dictation_session_start(s_dictation_session);
    }
    #endif
  } else {
    // Messaggio predefinito
    char *msg = s_canned_messages[row];
    send_chat_message(msg);
    window_stack_pop(true);
  }
}

static uint16_t chat_user_menu_get_num_rows_callback(MenuLayer *menu_layer, uint16_t section_index, void *data) {
  return s_chat_users_loaded && s_chat_user_count > 0 ? s_chat_user_count : 1;
}

static void chat_user_menu_draw_row_callback(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *data) {
  const char *label = "Caricamento...";
  if (s_chat_users_loaded) {
    label = s_chat_user_count > 0 ? s_chat_users[cell_index->row] : "Nessun utente";
  }
  menu_cell_basic_draw(ctx, cell_layer, label, NULL, NULL);
}

static void chat_user_menu_select_callback(MenuLayer *menu_layer, MenuIndex *cell_index, void *data) {
  if (!s_chat_users_loaded || s_chat_user_count == 0) return;

  snprintf(s_selected_chat_user, sizeof(s_selected_chat_user), "%s", s_chat_users[cell_index->row]);
  window_stack_remove(s_chat_user_window, true);
  if (!s_canned_window) {
    s_canned_window = window_create();
    window_set_window_handlers(s_canned_window, (WindowHandlers) {
      .load = canned_window_load,
      .unload = canned_window_unload,
    });
  }
  window_stack_push(s_canned_window, true);
}

static void chat_user_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_chat_user_menu_layer = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_chat_user_menu_layer, NULL, (MenuLayerCallbacks){
    .get_num_rows = chat_user_menu_get_num_rows_callback,
    .draw_row = chat_user_menu_draw_row_callback,
    .select_click = chat_user_menu_select_callback,
  });
  menu_layer_set_click_config_onto_window(s_chat_user_menu_layer, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_chat_user_menu_layer));
}

static void chat_user_window_unload(Window *window) {
  menu_layer_destroy(s_chat_user_menu_layer);
  s_chat_user_menu_layer = NULL;
}

static void canned_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_canned_menu_layer = menu_layer_create(bounds);
  menu_layer_set_callbacks(s_canned_menu_layer, NULL, (MenuLayerCallbacks){
    .get_num_rows = canned_menu_get_num_rows_callback,
    .draw_row = canned_menu_draw_row_callback,
    .select_click = canned_menu_select_callback,
  });
  
  menu_layer_set_click_config_onto_window(s_canned_menu_layer, window);
  layer_add_child(window_layer, menu_layer_get_layer(s_canned_menu_layer));
}

static void canned_window_unload(Window *window) {
  menu_layer_destroy(s_canned_menu_layer);
  s_canned_menu_layer = NULL;
}

static void chat_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (!s_chat_user_window) {
    s_chat_user_window = window_create();
    window_set_window_handlers(s_chat_user_window, (WindowHandlers) {
      .load = chat_user_window_load,
      .unload = chat_user_window_unload,
    });
  }
  window_stack_push(s_chat_user_window, true);
}

static void chat_click_config_provider(void *context) {
  // Gestione manuale dello scroll per permettere l'uso del tasto Select per aprire i messaggi predefiniti
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 100, chat_up_click_handler);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 100, chat_down_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, chat_select_click_handler);
}

static void chat_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  s_chat_bounds = layer_get_bounds(window_layer);

  // Pulisce il buffer all'apertura
  s_chat_count = 0;
  s_chat_index = 0;

  GRect view = s_chat_bounds;
  view.origin.y += CHAT_HEADER_H;
  view.size.h -= CHAT_HEADER_H + CHAT_FOOTER_H;
  s_chat_scroll_layer = scroll_layer_create(view);
  scroll_layer_set_shadow_hidden(s_chat_scroll_layer, true);

  s_chat_text_layer = text_layer_create(view);
  text_layer_set_background_color(s_chat_text_layer, GColorClear);
  text_layer_set_text_color(s_chat_text_layer, GColorBlack);
  text_layer_set_text_alignment(s_chat_text_layer, GTextAlignmentCenter);
  scroll_layer_add_child(s_chat_scroll_layer, text_layer_get_layer(s_chat_text_layer));

  s_chat_position_layer = text_layer_create(
      GRect(0, s_chat_bounds.size.h - CHAT_FOOTER_H, s_chat_bounds.size.w, CHAT_FOOTER_H));
  text_layer_set_background_color(s_chat_position_layer, GColorClear);
  text_layer_set_text_color(s_chat_position_layer, GColorBlack);
  text_layer_set_font(s_chat_position_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  text_layer_set_text_alignment(s_chat_position_layer, GTextAlignmentCenter);

  // Intestazione in alto: mittente o destinatario
  s_chat_header_layer = text_layer_create(GRect(PBL_IF_ROUND_ELSE(30, 4), PBL_IF_ROUND_ELSE(6, -4),
      s_chat_bounds.size.w - 2 * PBL_IF_ROUND_ELSE(30, 4), 50));
  text_layer_set_background_color(s_chat_header_layer, GColorClear);
  text_layer_set_text_color(s_chat_header_layer, GColorBlack);
  text_layer_set_font(s_chat_header_layer, fonts_get_system_font(CHAT_FONT_KEY));
  text_layer_set_text_alignment(s_chat_header_layer, GTextAlignmentCenter);
  text_layer_set_overflow_mode(s_chat_header_layer, GTextOverflowModeTrailingEllipsis);

  // Impostiamo il provider personalizzato invece di quello standard di ScrollLayer
  window_set_click_config_provider(window, chat_click_config_provider);

  layer_add_child(window_layer, scroll_layer_get_layer(s_chat_scroll_layer));
  layer_add_child(window_layer, text_layer_get_layer(s_chat_position_layer));
  layer_add_child(window_layer, text_layer_get_layer(s_chat_header_layer));
  show_chat_message(0, false);

  // Inizializza sessione di dettatura
  #if defined(PBL_MICROPHONE)
  s_dictation_session = dictation_session_create(sizeof(s_last_dictation), dictation_session_callback, NULL);
  dictation_session_enable_confirmation(s_dictation_session, true);
  #endif

  // Avvisa JS che la chat è attiva
  send_chat_active(true);

  // Disabilita il timeout di chiusura automatica nella chat
  if (s_auto_close_timer) {
    app_timer_cancel(s_auto_close_timer);
    s_auto_close_timer = NULL;
  }
}

static void chat_window_unload(Window *window) {
  // Avvisa JS che la chat è disattivata
  send_chat_active(false);
  
  // Riavvia il timer quando si esce dalla chat
  reset_auto_close_timer();
  
  #if defined(PBL_MICROPHONE)
  if (s_dictation_session) {
    dictation_session_destroy(s_dictation_session);
    s_dictation_session = NULL;
  }
  #endif
  
  for (int i = 0; i < s_chat_count; i++) {
    free(s_chat_texts[i]);
  }
  s_chat_count = 0;
  text_layer_destroy(s_chat_text_layer);
  text_layer_destroy(s_chat_position_layer);
  text_layer_destroy(s_chat_header_layer);
  scroll_layer_destroy(s_chat_scroll_layer);
  s_chat_scroll_layer = NULL;
}

// --- Music Window ---
static TextLayer *s_music_layer;
static TextLayer *s_music_title_layer;
static char s_music_title_str[64] = "Media Player";

static void music_send_command(char *cmd) {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_cstring(iter, KEY_LAUNCH_APP, cmd);
    app_message_outbox_send();
    vibes_short_pulse();
  } else {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Music command failed: outbox busy");
  }
}

static void music_up_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  music_send_command("music_prev");
}

static void music_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  music_send_command("music_play_pause");
}

static void music_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  music_send_command("music_next");
}

static void music_up_long_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  music_send_command("volume_up");
}

static void music_down_long_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  music_send_command("volume_down");
}

static void music_click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, music_up_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, music_select_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, music_down_click_handler);
  window_long_click_subscribe(BUTTON_ID_UP, 500, music_up_long_click_handler, NULL);
  window_long_click_subscribe(BUTTON_ID_DOWN, 500, music_down_long_click_handler, NULL);
}

// Wrapper per il callback del timer che rispetta la firma corretta
static void music_timer_callback(void *data) {
  music_send_command((char*)data);
}

static void music_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Layer Titolo (in alto)
  s_music_title_layer = text_layer_create(GRect(0, 0, bounds.size.w, 80));
  text_layer_set_text(s_music_title_layer, s_music_title_str);
  text_layer_set_text_alignment(s_music_title_layer, GTextAlignmentCenter);
  text_layer_set_font(s_music_title_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_background_color(s_music_title_layer, GColorBlack);
  text_layer_set_text_color(s_music_title_layer, GColorWhite);
  text_layer_set_overflow_mode(s_music_title_layer, GTextOverflowModeWordWrap);
  layer_add_child(window_layer, text_layer_get_layer(s_music_title_layer));

  // Layer Controlli (in basso)
  s_music_layer = text_layer_create(GRect(0, 80, bounds.size.w, bounds.size.h - (PBL_IF_ROUND_ELSE(100, 80))));
  text_layer_set_text(s_music_layer, "UP: < / Vol+\nSEL: Play/Pause\nDOWN: > / Vol-");
  text_layer_set_text_alignment(s_music_layer, GTextAlignmentCenter);
  text_layer_set_font(s_music_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  text_layer_set_background_color(s_music_layer, GColorBlack);
  text_layer_set_text_color(s_music_layer, GColorWhite);
  layer_add_child(window_layer, text_layer_get_layer(s_music_layer));
  
  window_set_click_config_provider(window, music_click_config_provider);

  // Richiedi aggiornamento stato musica all'apertura
  app_timer_register(1500, music_timer_callback, "get_music_info");
}

static void music_window_unload(Window *window) {
  text_layer_destroy(s_music_layer);
  s_music_layer = NULL;
  text_layer_destroy(s_music_title_layer);
  s_music_title_layer = NULL;
}
// -----------------------------

static void chart_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  // Ridimensiona lo spessore del gauge in base alla dimensione dello schermo
  int thickness = bounds.size.w / 7;
  
  // Su schermi rotondi, restringiamo leggermente il raggio per non toccare i bordi
  GRect inset_bounds = PBL_IF_ROUND_ELSE(grect_inset(bounds, GEdgeInsets(5)), bounds);
  
  // Angoli per il semicerchio superiore (da ore 9 a ore 3 in senso orario)
  int32_t start_angle = TRIG_MAX_ANGLE * 3 / 4;
  int32_t total_span = TRIG_MAX_ANGLE / 2;

  #if defined(PBL_COLOR)
  // 1. Disegna i segmenti di severità a spessore pieno (riempiono tutto il semicerchio)
  graphics_context_set_fill_color(ctx, GColorGreen);
  graphics_fill_radial(ctx, inset_bounds, GOvalScaleModeFitCircle, thickness, start_angle, start_angle + (total_span / 2));
  
  graphics_context_set_fill_color(ctx, GColorYellow);
  graphics_fill_radial(ctx, inset_bounds, GOvalScaleModeFitCircle, thickness, start_angle + (total_span / 2), start_angle + (3 * total_span / 4));
  
  graphics_context_set_fill_color(ctx, GColorRed);
  graphics_fill_radial(ctx, inset_bounds, GOvalScaleModeFitCircle, thickness, start_angle + (3 * total_span / 4), start_angle + total_span);
  #else
  // 1. Disegna i segmenti con tre tonalità distinte (Bianco, Grigio, Nero)
  // Su Pebble B&W, Light e Dark Gray sono identici, quindi usiamo il Bianco per la zona "safe".
  // Primo segmento: Bianco
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_radial(ctx, inset_bounds, GOvalScaleModeFitCircle, thickness, start_angle, start_angle + (total_span / 2));
  
  // Secondo segmento: Grigio (Dithering 50%)
  graphics_context_set_fill_color(ctx, GColorLightGray);
  graphics_fill_radial(ctx, inset_bounds, GOvalScaleModeFitCircle, thickness, start_angle + (total_span / 2), start_angle + (3 * total_span / 4));
  
  // Terzo segmento: Nero pieno
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_radial(ctx, inset_bounds, GOvalScaleModeFitCircle, thickness, start_angle + (3 * total_span / 4), start_angle + total_span);

  // Aggiungiamo un contorno nero per definire la forma del gauge (essenziale per vedere il bianco)
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 1);
  graphics_draw_arc(ctx, inset_bounds, GOvalScaleModeFitCircle, start_angle, start_angle + total_span);
  graphics_draw_arc(ctx, grect_inset(inset_bounds, GEdgeInsets(thickness)), GOvalScaleModeFitCircle, start_angle, start_angle + total_span);
  graphics_draw_line(ctx, GPoint(inset_bounds.origin.x, inset_bounds.size.h / 2), GPoint(inset_bounds.origin.x + thickness, inset_bounds.size.h / 2));
  graphics_draw_line(ctx, GPoint(inset_bounds.origin.x + inset_bounds.size.w - thickness, inset_bounds.size.h / 2), GPoint(inset_bounds.origin.x + inset_bounds.size.w, inset_bounds.size.h / 2));
  #endif

  // 2. Disegna i segni di spunta (ticks) bianchi per separare i segmenti
  GPoint center = GPoint(inset_bounds.origin.x + inset_bounds.size.w / 2, inset_bounds.origin.y + inset_bounds.size.h / 2);
  uint16_t radius = inset_bounds.size.w / 2;
  
  // Sui modelli B&W usiamo il nero per i ticks, altrimenti sarebbero invisibili sul bianco/grigio
  graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorWhite, GColorBlack));
  graphics_context_set_stroke_width(ctx, 2);
  
  int32_t tick_angles[2] = {
    start_angle + (total_span / 2),
    start_angle + (3 * total_span / 4)
  };

  for (int i = 0; i < 2; i++) {
    GPoint p1 = {
      .x = (int16_t)(sin_lookup(tick_angles[i]) * (int32_t)(radius - thickness) / TRIG_MAX_RATIO) + center.x,
      .y = (int16_t)(-cos_lookup(tick_angles[i]) * (int32_t)(radius - thickness) / TRIG_MAX_RATIO) + center.y,
    };
    GPoint p2 = {
      .x = (int16_t)(sin_lookup(tick_angles[i]) * (int32_t)radius / TRIG_MAX_RATIO) + center.x,
      .y = (int16_t)(-cos_lookup(tick_angles[i]) * (int32_t)radius / TRIG_MAX_RATIO) + center.y,
    };
    graphics_draw_line(ctx, p1, p2);
  }

  // 3. Disegna la lancetta (needle)
  int32_t val_angle = start_angle + (total_span * s_sensor_percent / 100);
  // Clamp dell'angolo per sicurezza
  if (s_sensor_percent >= 100) val_angle = start_angle + total_span;
  if (s_sensor_percent <= 0) val_angle = start_angle;
  // Calcoliamo la posizione della punta della lancetta usando seno e coseno
  GPoint needle_end = {
    .x = (int16_t)(sin_lookup(val_angle) * (int32_t)radius / TRIG_MAX_RATIO) + center.x,
    .y = (int16_t)(-cos_lookup(val_angle) * (int32_t)radius / TRIG_MAX_RATIO) + center.y,
  };

  // Disegno della lancetta bianca con bordo nero per visibilità
  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 8);
  graphics_draw_line(ctx, center, needle_end);
  
  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_stroke_width(ctx, 4);
  graphics_draw_line(ctx, center, needle_end);

  // Perno centrale della lancetta
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_circle(ctx, center, 5);
}

static void graph_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  if (!layer) return;
  if (s_history_count < 2) {
    graphics_context_set_text_color(ctx, GColorBlack);
    graphics_draw_text(ctx, "Loading data...", fonts_get_system_font(FONT_KEY_GOTHIC_18), 
                       GRect(0, bounds.size.h/2 - 10, bounds.size.w, 30), 
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
    return;
  }

  // Limite massimo di punti per l'array allocato (40)
  int actual_history_count = s_history_count;
  if (actual_history_count > 40) actual_history_count = 40;
  
  int min_val = s_history_visual_min;
  int max_val = s_history_visual_max;
  if (max_val == min_val) { max_val += 10; } 

  graphics_context_set_stroke_color(ctx, GColorBlack);
  graphics_context_set_stroke_width(ctx, 2);

  int graph_padding_y = 5; // Piccolo padding interno al layer del grafico
  int graph_h = bounds.size.h - (graph_padding_y * 2);

  for (int i = 0; i < actual_history_count - 1; i++) {
    int x1 = (i * bounds.size.w) / (actual_history_count - 1);
    int y1 = bounds.size.h - graph_padding_y - ((s_history_data[i] - min_val) * graph_h) / (max_val - min_val);
    int x2 = ((i + 1) * bounds.size.w) / (actual_history_count - 1);
    int y2 = bounds.size.h - graph_padding_y - ((s_history_data[i+1] - min_val) * graph_h) / (max_val - min_val);
    graphics_draw_line(ctx, GPoint(x1, y1), GPoint(x2, y2));
  }

  // Disegna linee verticali per indicare le ore (5 linee per dividere le 6 ore)
  int num_lines = s_history_duration_hours;
  graphics_context_set_stroke_width(ctx, 1);
  graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorRed, GColorLightGray));
  for (int i = 1; i < num_lines; i++) {
    int x = (i * bounds.size.w) / num_lines;
    graphics_draw_line(ctx, GPoint(x, 0), GPoint(x, bounds.size.h));
  }
}

static void request_history_data() {
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_int32(iter, KEY_GET_HISTORY, s_history_duration_hours); 
    app_message_outbox_send();
    APP_LOG(APP_LOG_LEVEL_DEBUG, "Graph: Requesting last %d hours", s_history_duration_hours);
  } else {
    APP_LOG(APP_LOG_LEVEL_ERROR, "Graph: Failed to start outbox for history request");
  }
}

static void graph_up_click_handler(ClickRecognizerRef recognizer, void *context) {
  s_history_duration_hours += 6; // Aumenta durata
  request_history_data();
}

static void graph_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_history_duration_hours > 6) { 
    s_history_duration_hours -= 6;
    request_history_data();
  }
}

static void graph_click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, graph_up_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, graph_down_click_handler);
}

static void graph_window_load(Window *window) {
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Graph: Loading window...");
  Layer *window_layer = window_get_root_layer(window);
  GRect window_bounds = layer_get_bounds(window_layer);

  // Layer Titolo e Max (in alto, 2 righe)
  s_graph_title_layer = text_layer_create(GRect(0, 0, window_bounds.size.w, 55));
  if (s_graph_title_layer) {
    text_layer_set_text(s_graph_title_layer, "Loading...");
    text_layer_set_text_alignment(s_graph_title_layer, GTextAlignmentCenter);
    text_layer_set_font(s_graph_title_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
    layer_add_child(window_layer, text_layer_get_layer(s_graph_title_layer));
  }

  // Layer Min (in basso, 1 riga)
  s_graph_min_layer = text_layer_create(GRect(0, window_bounds.size.h - 30, window_bounds.size.w, 30));
  if (s_graph_min_layer) {
    text_layer_set_text(s_graph_min_layer, "Loading..."); // Consistent initial text
    text_layer_set_text_alignment(s_graph_min_layer, GTextAlignmentCenter);
    text_layer_set_font(s_graph_min_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
    layer_add_child(window_layer, text_layer_get_layer(s_graph_min_layer));
  }

  // Layer del grafico (compreso tra i due layer di testo, altezza adattata)
  s_graph_layer = layer_create(GRect(0, 55, window_bounds.size.w, window_bounds.size.h - 55 - 30)); 
  if (s_graph_layer) {
    layer_set_update_proc(s_graph_layer, graph_update_proc);
    layer_add_child(window_layer, s_graph_layer);
  }

  window_set_click_config_provider(window, graph_click_config_provider);
  request_history_data(); // Richiedi i dati con l'offset iniziale
}

static void graph_window_unload(Window *window) {
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Graph: Unloading window...");
  if (s_graph_title_layer) {
    text_layer_destroy(s_graph_title_layer);
    s_graph_title_layer = NULL;
  }
  if (s_graph_min_layer) {
    text_layer_destroy(s_graph_min_layer);
    s_graph_min_layer = NULL;
  }
  if (s_graph_layer) {
    layer_destroy(s_graph_layer);
    s_graph_layer = NULL;
  }
  s_history_duration_hours = 6; // Reset durata all'uscita
  reset_auto_close_timer();
}

// Animazione lancetta gauge: interpolazione verso s_target_percent
static void gauge_anim_callback(void *data) {
  s_gauge_anim_timer = NULL;

  if (s_sensor_percent == s_target_percent) return;

  int diff = s_target_percent - s_sensor_percent;
  // Passo proporzionale alla distanza (più fluido all'inizio, preciso alla fine)
  int step = diff / 6;
  if (step == 0) step = (diff > 0) ? 1 : -1;

  s_sensor_percent += step;

  // Clamp per non oltrepassare il target
  if ((step > 0 && s_sensor_percent > s_target_percent) ||
      (step < 0 && s_sensor_percent < s_target_percent)) {
    s_sensor_percent = s_target_percent;
  }

  if (s_chart_layer) layer_mark_dirty(s_chart_layer);

  if (s_sensor_percent != s_target_percent) {
    s_gauge_anim_timer = app_timer_register(33, gauge_anim_callback, NULL); // ~30 fps
  }
}

static void start_gauge_animation(int new_percent) {
  if (new_percent < 0) new_percent = 0;
  if (new_percent > 100) new_percent = 100;

  s_start_percent = s_sensor_percent;
  s_target_percent = new_percent;

  // Se già al target o differenza trascurabile, aggiorna subito
  if (s_sensor_percent == s_target_percent) {
    if (s_chart_layer) layer_mark_dirty(s_chart_layer);
    return;
  }

  // Annulla animazione in corso e avvia nuova
  if (s_gauge_anim_timer) {
    app_timer_cancel(s_gauge_anim_timer);
    s_gauge_anim_timer = NULL;
  }
  s_gauge_anim_timer = app_timer_register(16, gauge_anim_callback, NULL);
}

static void update_sensor_display() {
  // Implementazione manuale di parsing e arrotondamento per evitare atof()
  // che causa errori di linker su Pebble SDK
  int integer_part = 0;
  int decimal_digit = 0;
  char *unit = "";
  
  char *p = s_sensor_value_str;
  // Salta eventuali spazi iniziali
  while (*p == ' ') p++;

  // Estrae la parte intera
  while (*p >= '0' && *p <= '9') {
    integer_part = (integer_part * 10) + (*p - '0');
    p++;
  }

  // Se c'è un punto o una virgola, guarda la prima cifra decimale per arrotondare
  if (*p == '.' || *p == ',') {
    p++;
    if (*p >= '0' && *p <= '9') {
      decimal_digit = *p - '0';
      p++;
    }
    // Salta eventuali altri decimali
    while (*p >= '0' && *p <= '9') p++;
  }

  // Arrotondamento (se decimale >= 5, aggiungi 1)
  int rounded_val = (decimal_digit >= 5) ? integer_part + 1 : integer_part;

  // Il resto della stringa è l'unità di misura
  while (*p == ' ') p++; // Salta spazi tra numero e unità
  unit = p;

  // Ricostruiamo la stringa senza decimali per il display
  static char s_rounded_val_str[48];
  if (unit && *unit != '\0') {
    snprintf(s_rounded_val_str, sizeof(s_rounded_val_str), "%d %s", rounded_val, unit);
  } else {
    snprintf(s_rounded_val_str, sizeof(s_rounded_val_str), "%d", rounded_val);
  }

  text_layer_set_text(s_countdown_layer, s_rounded_val_str);
  text_layer_set_text(s_sensor_name_layer, s_sensor_name_str);
  
  // Calcola la percentuale target
  int new_percent = 0;
  // Se l'unità contiene 'W' (Watt) o il valore supera 100, usiamo la scala 0-4000
  if (rounded_val > 100 || strstr(unit, "W") != NULL) {
    new_percent = (rounded_val * 100) / 4000;
  } else {
    new_percent = rounded_val;
  }
  if (new_percent < 0) new_percent = 0;
  if (new_percent > 100) new_percent = 100;

  // Avvia animazione della lancetta verso il nuovo valore
  start_gauge_animation(new_percent);
}

static void trigger_light_toggle(int index) {
  if (index < 0 || index >= s_num_lights) return;

  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_cstring(iter, KEY_TOGGLE_LIGHT, s_lights[index].entity);
    app_message_outbox_send();
  }

  // Feedback ottico immediato: inverti lo stato locale
  if (strcmp(s_lights[index].state, "on") == 0) {
    snprintf(s_lights[index].state, sizeof(s_lights[index].state), "off");
  } else if (strcmp(s_lights[index].state, "off") == 0) {
    snprintf(s_lights[index].state, sizeof(s_lights[index].state), "on");
  }

  vibes_short_pulse();
}

static void update_light_display(void) {
  if (!s_light_name_layer || !s_light_state_layer) return;

  if (s_num_lights == 0) {
    text_layer_set_text(s_light_name_layer, "Nessun dispositivo");
    text_layer_set_text(s_light_state_layer, "");
    if (s_light_index_layer) text_layer_set_text(s_light_index_layer, "");
    window_set_background_color(s_menu_window, GColorWhite);
    return;
  }

  if (s_current_light_index >= s_num_lights) s_current_light_index = 0;
  if (s_current_light_index < 0) s_current_light_index = s_num_lights - 1;

  Light *light = &s_lights[s_current_light_index];
  bool is_on = (strcmp(light->state, "on") == 0);

  text_layer_set_text(s_light_name_layer, light->name);

  if (strcmp(light->state, "offline") == 0) {
    text_layer_set_text(s_light_state_layer, "OFFLINE");
  } else {
    text_layer_set_text(s_light_state_layer, is_on ? "ON" : "OFF");
  }

  static char index_str[16];
  snprintf(index_str, sizeof(index_str), "%d / %d", s_current_light_index + 1, s_num_lights);
  if (s_light_index_layer) text_layer_set_text(s_light_index_layer, index_str);

  // Sfondo colorato in base allo stato
  #if defined(PBL_COLOR)
  if (strcmp(light->state, "offline") == 0) {
    window_set_background_color(s_menu_window, GColorLightGray);
  } else if (is_on) {
    window_set_background_color(s_menu_window, GColorChromeYellow);
  } else {
    window_set_background_color(s_menu_window, GColorWhite);
  }
  text_layer_set_text_color(s_light_name_layer, GColorBlack);
  text_layer_set_text_color(s_light_state_layer, GColorBlack);
  if (s_light_index_layer) text_layer_set_text_color(s_light_index_layer, GColorDarkGray);
  #else
  window_set_background_color(s_menu_window, is_on ? GColorBlack : GColorWhite);
  text_layer_set_text_color(s_light_name_layer, is_on ? GColorWhite : GColorBlack);
  text_layer_set_text_color(s_light_state_layer, is_on ? GColorWhite : GColorBlack);
  if (s_light_index_layer) text_layer_set_text_color(s_light_index_layer, is_on ? GColorLightGray : GColorDarkGray);
  #endif
}

static void update_menu(void) {
  if (s_menu_window && window_stack_get_top_window() == s_menu_window) {
    update_light_display();
  }
}

static void inbox_received_handler(DictionaryIterator *iter, void *context) {
  Tuple *sensor_tuple = dict_find(iter, KEY_SENSOR_VALUE);
  Tuple *name_tuple = dict_find(iter, KEY_SENSOR_NAME);
  Tuple *idx_tuple = dict_find(iter, KEY_LIGHT_INDEX);
  Tuple *unit_tuple = dict_find(iter, KEY_SENSOR_UNIT);
  Tuple *chat_tuple = dict_find(iter, KEY_CHAT_TEXT);
  Tuple *nick_tuple = dict_find(iter, KEY_NICKNAME);
  Tuple *music_title_tuple = dict_find(iter, KEY_MUSIC_TITLE);
  Tuple *config_open_tuple = dict_find(iter, KEY_CONFIG_OPEN);
  Tuple *history_tuple = dict_find(iter, KEY_HISTORY_DATA);
  Tuple *global_max_tuple = dict_find(iter, KEY_GLOBAL_MAX); // Nuovo
  Tuple *global_min_tuple = dict_find(iter, KEY_GLOBAL_MIN); // Nuovo
  Tuple *chat_user_count_tuple = dict_find(iter, KEY_CHAT_USER_COUNT);
  Tuple *chat_user_index_tuple = dict_find(iter, KEY_CHAT_USER_INDEX);
  Tuple *chat_user_name_tuple = dict_find(iter, KEY_CHAT_USER_NAME);
  
  if (nick_tuple) {
    snprintf(s_pebble_nickname, sizeof(s_pebble_nickname), "%s", nick_tuple->value->cstring);
  }

  if (unit_tuple) {
    snprintf(s_unit_str, sizeof(s_unit_str), "%s", unit_tuple->value->cstring);
  }

  if (name_tuple) {
    snprintf(s_sensor_name_str, sizeof(s_sensor_name_str), "%s", name_tuple->value->cstring);
  }

  if (sensor_tuple) {
    // Riceviamo il valore del sensore selezionato
    snprintf(s_sensor_value_str, sizeof(s_sensor_value_str), "%s", sensor_tuple->value->cstring);
    update_sensor_display();
  }

  if (idx_tuple) {
    int idx = idx_tuple->value->int32;
    if (idx < 20) {
      Tuple *name_tuple = dict_find(iter, KEY_LIGHT_NAME);
      Tuple *state_tuple = dict_find(iter, KEY_LIGHT_STATE);
      Tuple *entity_tuple = dict_find(iter, KEY_LIGHT_ENTITY);
      
      if (name_tuple) snprintf(s_lights[idx].name, sizeof(s_lights[idx].name), "%s", name_tuple->value->cstring);
      if (state_tuple) snprintf(s_lights[idx].state, sizeof(s_lights[idx].state), "%s", state_tuple->value->cstring);
      if (entity_tuple) snprintf(s_lights[idx].entity, sizeof(s_lights[idx].entity), "%s", entity_tuple->value->cstring);
      
      if (idx >= s_num_lights) s_num_lights = idx + 1;
      update_menu();
    }
  }

  if (chat_tuple) {
    add_chat_message(chat_tuple->value->cstring);
  }

  if (chat_user_count_tuple) {
    s_chat_user_count = chat_user_count_tuple->value->int32;
    if (s_chat_user_count > MAX_CHAT_USERS) s_chat_user_count = MAX_CHAT_USERS;
    s_chat_users_received = 0;
    s_chat_users_loaded = s_chat_user_count == 0;
    if (s_chat_user_menu_layer) menu_layer_reload_data(s_chat_user_menu_layer);
  }

  if (chat_user_index_tuple && chat_user_name_tuple) {
    int index = chat_user_index_tuple->value->int32;
    if (index >= 0 && index < s_chat_user_count && index < MAX_CHAT_USERS) {
      snprintf(s_chat_users[index], sizeof(s_chat_users[index]), "%s", chat_user_name_tuple->value->cstring);
      if (index >= s_chat_users_received) s_chat_users_received = index + 1;
      s_chat_users_loaded = s_chat_users_received >= s_chat_user_count;
      if (s_chat_user_menu_layer) menu_layer_reload_data(s_chat_user_menu_layer);
    }
  }

  if (music_title_tuple) {
    snprintf(s_music_title_str, sizeof(s_music_title_str), "%s", music_title_tuple->value->cstring);
    if (s_music_title_layer) {
      text_layer_set_text(s_music_title_layer, s_music_title_str);
    }
  }

  if (config_open_tuple) {
    if (config_open_tuple->value->int32 == 1) {
      if (s_auto_close_timer) {
        app_timer_cancel(s_auto_close_timer);
        s_auto_close_timer = NULL;
      }
    } else {
      reset_auto_close_timer();
    }
  }

  if (history_tuple) {
    char *str = history_tuple->value->cstring;
    s_history_count = 0;
    char *p = str;
    while (p && *p != '\0' && s_history_count < 40) {
      s_history_data[s_history_count++] = atoi(p);
      p = strchr(p, ',');
      if (p) p++;
    }

    char time_range_str[32];
    snprintf(time_range_str, sizeof(time_range_str), "LAST %d HOURS", s_history_duration_hours);

    // Variabili per i valori da visualizzare
    int display_min_val = 0;
    int display_max_val = 0;
    bool has_data_to_display = false;

    if (global_max_tuple && global_min_tuple) {
      display_max_val = global_max_tuple->value->int32;
      display_min_val = global_min_tuple->value->int32;
      has_data_to_display = true;
    }

    // Aggiorna le variabili globali per la scala del grafico
    if (has_data_to_display) {
      s_history_visual_min = display_min_val;
      s_history_visual_max = display_max_val;
    }

    if (has_data_to_display) {
      snprintf(s_graph_max_str, sizeof(s_graph_max_str), "%s\nMax: %s%d.%d %s",
               time_range_str, (display_max_val < 0 && display_max_val > -10) ? "-" : "",
               display_max_val / 10, abs(display_max_val % 10), s_unit_str);
      snprintf(s_graph_min_str, sizeof(s_graph_min_str), "Min: %s%d.%d %s",
               (display_min_val < 0 && display_min_val > -10) ? "-" : "",
               display_min_val / 10, abs(display_min_val % 10), s_unit_str);
    } else {
      snprintf(s_graph_max_str, sizeof(s_graph_max_str), "%s\nNo data", time_range_str);
      snprintf(s_graph_min_str, sizeof(s_graph_min_str), "No data");
    }

    if (s_graph_title_layer) text_layer_set_text(s_graph_title_layer, s_graph_max_str);
    if (s_graph_min_layer) text_layer_set_text(s_graph_min_layer, s_graph_min_str);
    if (s_graph_layer) layer_mark_dirty(s_graph_layer); // Forza il ridisegno del grafico
  }
}

static void menu_up_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  if (s_num_lights == 0) return;
  s_current_light_index--;
  if (s_current_light_index < 0) s_current_light_index = s_num_lights - 1;
  update_light_display();
}

static void menu_down_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  if (s_num_lights == 0) return;
  s_current_light_index++;
  if (s_current_light_index >= s_num_lights) s_current_light_index = 0;
  update_light_display();
}

static void menu_select_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  trigger_light_toggle(s_current_light_index);
  update_light_display();
}

static void menu_click_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, menu_select_click_handler);
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 200, menu_up_click_handler);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 200, menu_down_click_handler);
}

static void prv_menu_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Indice in alto (es. "2 / 5")
  s_light_index_layer = text_layer_create(GRect(0, PBL_IF_ROUND_ELSE(10, 4), bounds.size.w, 24));
  text_layer_set_background_color(s_light_index_layer, GColorClear);
  text_layer_set_text_alignment(s_light_index_layer, GTextAlignmentCenter);
  text_layer_set_font(s_light_index_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  layer_add_child(window_layer, text_layer_get_layer(s_light_index_layer));

  // Nome dispositivo - carattere molto grande, centrato, a pieno schermo
  int name_y = PBL_IF_ROUND_ELSE(35, 25);
  int name_h = PBL_IF_ROUND_ELSE(90, 85);
  s_light_name_layer = text_layer_create(GRect(2, name_y, bounds.size.w - 4, name_h));
  text_layer_set_background_color(s_light_name_layer, GColorClear);
  text_layer_set_text_alignment(s_light_name_layer, GTextAlignmentCenter);
  text_layer_set_font(s_light_name_layer, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD));
  text_layer_set_overflow_mode(s_light_name_layer, GTextOverflowModeWordWrap);
  layer_add_child(window_layer, text_layer_get_layer(s_light_name_layer));

  // Stato ON/OFF - carattere medio
  int state_y = PBL_IF_ROUND_ELSE(bounds.size.h - 55, bounds.size.h - 45);
  s_light_state_layer = text_layer_create(GRect(0, state_y, bounds.size.w, 36));
  text_layer_set_background_color(s_light_state_layer, GColorClear);
  text_layer_set_text_alignment(s_light_state_layer, GTextAlignmentCenter);
  text_layer_set_font(s_light_state_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
  layer_add_child(window_layer, text_layer_get_layer(s_light_state_layer));

  window_set_click_config_provider(window, menu_click_provider);

  if (s_current_light_index >= s_num_lights) s_current_light_index = 0;
  update_light_display();
}

static void prv_menu_window_unload(Window *window) {
  if (s_light_name_layer) {
    text_layer_destroy(s_light_name_layer);
    s_light_name_layer = NULL;
  }
  if (s_light_state_layer) {
    text_layer_destroy(s_light_state_layer);
    s_light_state_layer = NULL;
  }
  if (s_light_index_layer) {
    text_layer_destroy(s_light_index_layer);
    s_light_index_layer = NULL;
  }
}

static void reset_auto_close_timer() {
  if (s_auto_close_timer) {
    app_timer_reschedule(s_auto_close_timer, 10000);
  } else {
    s_auto_close_timer = app_timer_register(10000, auto_close_callback, NULL);
  }
}

static void auto_close_callback(void *data) {
  s_auto_close_timer = NULL;
  window_stack_pop_all(true);
}

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  if (!s_music_window) {
    s_music_window = window_create();
    window_set_window_handlers(s_music_window, (WindowHandlers) {
      .load = music_window_load,
      .unload = music_window_unload,
    });
  }
  window_stack_push(s_music_window, true);
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  if (!s_menu_window) {
    s_menu_window = window_create();
    window_set_window_handlers(s_menu_window, (WindowHandlers) {
      .load = prv_menu_window_load,
      .unload = prv_menu_window_unload,
    });
  }
  window_stack_push(s_menu_window, true);
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  reset_auto_close_timer();
  if (!s_chat_window) {
    s_chat_window = window_create();
    window_set_window_handlers(s_chat_window, (WindowHandlers) {
      .load = chat_window_load,
      .unload = chat_window_unload,
    });
  }
  window_stack_push(s_chat_window, true);
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
}

static void prv_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Imposta sfondo bianco
  window_set_background_color(window, GColorWhite);

  // Crea il layer per il Gauge (In alto, occupa la metà superiore)
  s_chart_layer = layer_create(GRect(0, 0, bounds.size.w, bounds.size.w));
  layer_set_update_proc(s_chart_layer, chart_update_proc);
  layer_add_child(window_layer, s_chart_layer);

  // Layer Sensore (Sotto il grafico, al centro)
  s_countdown_layer = text_layer_create(GRect(0, bounds.size.h / 2, bounds.size.w, 40));
  text_layer_set_background_color(s_countdown_layer, GColorClear);
  text_layer_set_text_color(s_countdown_layer, GColorBlack);
  text_layer_set_font(s_countdown_layer, fonts_get_system_font(PBL_IF_ROUND_ELSE(FONT_KEY_GOTHIC_28_BOLD, FONT_KEY_BITHAM_30_BLACK)));
  text_layer_set_text_alignment(s_countdown_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_countdown_layer));
  
  // Layer Nome Sensore (In basso)
  s_sensor_name_layer = text_layer_create(GRect(0, (bounds.size.h / 2) + 40, bounds.size.w, 20));
  text_layer_set_background_color(s_sensor_name_layer, GColorClear);
  text_layer_set_text_color(s_sensor_name_layer, GColorBlack);
  text_layer_set_font(s_sensor_name_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18));
  text_layer_set_text_alignment(s_sensor_name_layer, GTextAlignmentCenter);
  layer_add_child(window_layer, text_layer_get_layer(s_sensor_name_layer));

  // Abilita i click per aprire il menu
  window_set_click_config_provider(window, click_config_provider);
}

static void prv_window_unload(Window *window) {
  text_layer_destroy(s_countdown_layer);
  s_countdown_layer = NULL;
  text_layer_destroy(s_sensor_name_layer);
  s_sensor_name_layer = NULL;
  layer_destroy(s_chart_layer);
  s_chart_layer = NULL;
  if (s_feedback_timer) {
    app_timer_cancel(s_feedback_timer);
    s_feedback_timer = NULL;
  }
  if (s_auto_close_timer) {
    app_timer_cancel(s_auto_close_timer);
    s_auto_close_timer = NULL;
  }
  if (s_gauge_anim_timer) {
    app_timer_cancel(s_gauge_anim_timer);
    s_gauge_anim_timer = NULL;
  }
}

static bool s_can_shake = true;

static void shake_cooldown_callback(void *data) {
  s_can_shake = true;
}

static void accel_tap_handler(AccelAxisType axis, int32_t direction) {
  if (!s_can_shake) return;

  Window *top_window = window_stack_get_top_window();
  
  // Se il grafico è già aperto o in apertura, ignora lo shake
  if (top_window == s_graph_window) return;

  if (s_menu_window && top_window == s_menu_window) {
    reset_auto_close_timer();
    s_can_shake = false;
    app_timer_register(1000, shake_cooldown_callback, NULL);

    trigger_light_toggle(s_current_light_index);
    update_light_display();
  } else if (top_window == s_window) {
    s_can_shake = false;
    app_timer_register(1000, shake_cooldown_callback, NULL);
    s_history_count = 0; // Reset dati precedenti

    // Blocca IMMEDIATAMENTE il timeout di chiusura automatica globale
    if (s_auto_close_timer) {
      app_timer_cancel(s_auto_close_timer);
      s_auto_close_timer = NULL;
    }

    if (!s_graph_window) {
      s_graph_window = window_create();
      window_set_window_handlers(s_graph_window, (WindowHandlers) {
        .load = graph_window_load,
        .unload = graph_window_unload,
      });
      if (!s_graph_window) { // Verifica se la creazione della finestra è fallita
        APP_LOG(APP_LOG_LEVEL_ERROR, "Failed to create graph window!");
        return; // Interrompi se la creazione della finestra non è riuscita
      }
    }
    window_stack_push(s_graph_window, true);
  }
}

static void outbox_sent_handler(DictionaryIterator *iter, void *context) {
  APP_LOG(APP_LOG_LEVEL_DEBUG, "Outbox sent successfully");
}

static void outbox_failed_handler(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Outbox failed: %d", (int)reason);
}

static void inbox_dropped_handler(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_ERROR, "Inbox dropped: %d", (int)reason);
}

static void prv_init(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  const bool animated = true;
  window_stack_push(s_window, animated);

  // Registra AppMessage per ricevere la configurazione
  app_message_register_inbox_received(inbox_received_handler);
  app_message_register_outbox_sent(outbox_sent_handler);
  app_message_register_outbox_failed(outbox_failed_handler);
  app_message_register_inbox_dropped(inbox_dropped_handler);
  app_message_open(1024, 1024); // Aumentato ulteriormente per evitare troncamenti su range ampi

  // Iscrizione al tap per il toggle
  accel_tap_service_subscribe(accel_tap_handler);

  // Chiudi automaticamente dopo 10 secondi
  s_auto_close_timer = app_timer_register(10000, auto_close_callback, NULL);
}

static void prv_deinit(void) {
  window_destroy(s_window);
  if (s_menu_window) window_destroy(s_menu_window);
  if (s_chat_window) window_destroy(s_chat_window);
  if (s_canned_window) window_destroy(s_canned_window);
  if (s_music_window) window_destroy(s_music_window);
  if (s_graph_window) window_destroy(s_graph_window);
  accel_tap_service_unsubscribe();
}

int main(void) {
  prv_init();

  APP_LOG(APP_LOG_LEVEL_DEBUG, "Done initializing, pushed window: %p", s_window);

  app_event_loop();
  prv_deinit();
}
