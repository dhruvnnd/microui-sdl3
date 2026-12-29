#include "SDL3/SDL_events.h"
#include <stdlib.h>
#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <microui.h>

#include "atlas.inl"

#define WIDTH 640
#define HEIGHT 480

typedef enum {
  COLOR_RESET,
  COLOR_RED,
  COLOR_GREEN,
  COLOR_YELLOW,
  COLOR_BLUE,
  COLOR_MAGENTA,
  COLOR_CYAN,
  COLOR_WHITE
} LogColor;

void write_log(const char *log, LogColor color) {
  const char *ansi_colors[] = {
      "\033[0m",  // Reset
      "\033[31m", // Red
      "\033[32m", // Green
      "\033[33m", // Yellow
      "\033[34m", // Blue
      "\033[35m", // Magenta
      "\033[36m", // Cyan
      "\033[37m"  // White
  };
  SDL_Log("%s%s%s", ansi_colors[color], log, ansi_colors[COLOR_RESET]);
}

int text_width(mu_Font font, const char *str, int len) {
  int res = 0;
  for (const char *p = str; *p && len--; p++) {
    if ((*p & 0xc0) == 0x80) {
      continue; // skip UTF-8 continuation bytes
    }
    int chr = mu_min((unsigned char)*p, 127);
    res += atlas[ATLAS_FONT + chr].w;
  }
  return res;
}

int text_height(mu_Font font) { return 16; }

static const char button_map[256] = {
    [SDL_BUTTON_LEFT & 0xff] = MU_MOUSE_LEFT,
    [SDL_BUTTON_RIGHT & 0xff] = MU_MOUSE_RIGHT,
    [SDL_BUTTON_MIDDLE & 0xff] = MU_MOUSE_MIDDLE,
};
static const char key_map[256] = {
    [SDLK_LSHIFT & 0xff] = MU_KEY_SHIFT,
    [SDLK_RSHIFT & 0xff] = MU_KEY_SHIFT,
    [SDLK_LCTRL & 0xff] = MU_KEY_CTRL,
    [SDLK_RCTRL & 0xff] = MU_KEY_CTRL,
    [SDLK_LALT & 0xff] = MU_KEY_ALT,
    [SDLK_RALT & 0xff] = MU_KEY_ALT,
    [SDLK_RETURN & 0xff] = MU_KEY_RETURN,
    [SDLK_BACKSPACE & 0xff] = MU_KEY_BACKSPACE,
};

typedef struct AppState {
  SDL_Window *window;
  SDL_Renderer *renderer;
  mu_Context ctx;

  SDL_Texture *texture;
  SDL_Surface *surface;
  void *pixels;
  int height, width;
} AppState;

SDL_AppResult SDL_AppInit(void **appstate, int argc, char *argv[]) {
  AppState *state = (AppState *)SDL_malloc(sizeof(AppState));
  if (!state)
    return SDL_APP_FAILURE;
  *appstate = state;

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    SDL_Log("couldn't initialize SDL: %s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  if (!SDL_CreateWindowAndRenderer("minimal", WIDTH, HEIGHT,
                                   SDL_WINDOW_RESIZABLE, &state->window,
                                   &state->renderer)) {
    SDL_Log("couldn't create SDL window/renderer: %s\n", SDL_GetError());
    return SDL_APP_FAILURE;
  }
  SDL_SetRenderLogicalPresentation(state->renderer, WIDTH, HEIGHT,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);

  state->height = ATLAS_HEIGHT;
  state->width = ATLAS_WIDTH;
  int bytes_per_pixel = 4; // RGBA8888
  int pitch = state->width * bytes_per_pixel;

  state->pixels = malloc(ATLAS_HEIGHT * ATLAS_WIDTH * 4);
  Uint32 *pixel_ptr = state->pixels;
  for (int i = 0; i < ATLAS_HEIGHT * ATLAS_WIDTH; i++) {
    Uint32 val = 0xFFFFFF00 | atlas_texture[i];
    pixel_ptr[i] = val;
  }

  state->surface =
      SDL_CreateSurfaceFrom(state->width, state->height,
                            SDL_PIXELFORMAT_RGBA8888, state->pixels, pitch);
  if (!state->surface) {
    SDL_Log("SDL ERROR: surface creation failed: %s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  state->texture =
      SDL_CreateTextureFromSurface(state->renderer, state->surface);
  if (!state->surface) {
    SDL_Log("SDL ERROR: texture creation failed: %s", SDL_GetError());
    return SDL_APP_FAILURE;
  }

  mu_init(&state->ctx);
  state->ctx.text_width = text_width;
  state->ctx.text_height = text_height;

  return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event) {
  AppState *state = (AppState *)appstate;
  mu_Context *ctx = &state->ctx;

  if (event->type == SDL_EVENT_QUIT)
    return SDL_APP_SUCCESS;

  char buf[256];
  SDL_GetEventDescription(event, buf, sizeof(buf));
  // SDL_Log("SDL EVENT: %s\n", buf);

  switch (event->type) {
  case SDL_EVENT_MOUSE_MOTION:
    mu_input_mousemove(ctx, event->motion.x, event->motion.y);
    break;
  case SDL_EVENT_MOUSE_WHEEL:
    mu_input_scroll(ctx, event->wheel.x, event->wheel.y);
    break;
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP:
    int b = button_map[event->button.button & 0xff];
    if (b && event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
      mu_input_mousedown(ctx, event->button.x, event->button.y, b);
    }
    if (b && event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
      mu_input_mouseup(ctx, event->button.x, event->button.y, b);
    }
    break;
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP:
    int c = key_map[event->key.key & 0xff];
    if (c && event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
      mu_input_mousedown(ctx, event->button.x, event->button.y, c);
    }
    if (c && event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
      mu_input_mouseup(ctx, event->button.x, event->button.y, c);
    }
    break;
  case SDL_EVENT_TEXT_INPUT:
    mu_input_text(ctx, event->text.text);
    break;
  }

  return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate) {
  AppState *state = (AppState *)appstate;
  mu_Context *ctx = &state->ctx;

  mu_begin(ctx);

  if (mu_begin_window_ex(ctx, "minimal example", mu_rect(0, 0, WIDTH, HEIGHT),
                         MU_OPT_NOCLOSE | MU_OPT_NOTITLE)) {
    mu_layout_row(ctx, 2, (int[]){WIDTH / 2, -1}, 0);

    mu_label(ctx, "first button: ");
    if (mu_button(ctx, "button1")) {
      write_log("MICROUI: pressed button1", COLOR_BLUE);
    }
    mu_label(ctx, "second button: ");
    if (mu_button(ctx, "button2")) {
      write_log("MICROUI: pressed button2", COLOR_BLUE);
    }

    mu_end_window(ctx);
  }

  mu_end(ctx);

  SDL_SetRenderDrawColor(state->renderer, 0, 0, 0, 255);
  SDL_RenderClear(state->renderer);

  mu_Command *cmd = NULL;
  while (mu_next_command(ctx, &cmd)) {
    switch (cmd->type) {
    case MU_COMMAND_JUMP:
      SDL_Log("MICROUI: MU_COMMAND_JUMP");
      break;
    case MU_COMMAND_TEXT: {
      // SDL_Log("MICROUI: MU_COMMAND_TEXT");
      Uint8 r, g, b, a;
      SDL_GetRenderDrawColor(state->renderer, &r, &g, &b, &a);
      SDL_SetRenderDrawColor(state->renderer, cmd->text.color.r,
                             cmd->text.color.g, cmd->text.color.b,
                             cmd->text.color.a);
      SDL_RenderDebugText(state->renderer, cmd->text.pos.x, cmd->text.pos.y,
                          cmd->text.str);
      SDL_SetRenderDrawColor(state->renderer, r, g, b, a);
      break;
    }
    case MU_COMMAND_RECT: {
      // SDL_Log("MICROUI: MU_COMMAND_RECT");
      SDL_SetRenderDrawColor(state->renderer, cmd->rect.color.r,
                             cmd->rect.color.g, cmd->rect.color.b,
                             cmd->rect.color.a);
      SDL_FRect rect = {.x = cmd->rect.rect.x,
                        .y = cmd->rect.rect.y,
                        .h = cmd->rect.rect.h,
                        .w = cmd->rect.rect.w};
      SDL_RenderFillRect(state->renderer, &rect);
      break;
    }
    case MU_COMMAND_CLIP: {
      SDL_Rect clip = {.x = cmd->clip.rect.x,
                       .y = cmd->clip.rect.y,
                       .h = cmd->clip.rect.h,
                       .w = cmd->clip.rect.w};
      if (cmd->clip.rect.w > 0) {
        SDL_SetRenderClipRect(state->renderer, &clip);
      } else {
        SDL_SetRenderClipRect(state->renderer, NULL);
      }
      break;
    }
    case MU_COMMAND_ICON: {
      SDL_FRect rect = {.x = cmd->clip.rect.x,
                        .y = cmd->clip.rect.y,
                        .h = cmd->clip.rect.h,
                        .w = cmd->clip.rect.w};
      mu_Rect r = atlas[cmd->icon.id];
      SDL_FRect srect = {.x = r.x, .y = r.y, .h = r.h, .w = r.w};
      SDL_RenderTexture(state->renderer, state->texture, &srect, &rect);
      break;
    }
    default:
      // SDL_Log("MICROUI: unhandled event");
      break;
    }
  }

  SDL_RenderPresent(state->renderer);

  return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult result) {
  if (appstate) {
    AppState *state = (AppState *)appstate;

    if (state->texture)
      SDL_DestroyTexture(state->texture);
    if (state->surface)
      SDL_DestroySurface(state->surface);
    if (state->pixels)
      free(state->pixels);

    if (state->renderer)
      SDL_DestroyRenderer(state->renderer);
    if (state->window)
      SDL_DestroyWindow(state->window);

    SDL_free(state);
  }
  SDL_Quit();
}
