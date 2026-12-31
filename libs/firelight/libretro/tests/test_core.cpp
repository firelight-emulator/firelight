#include "test_core_report.h"

#include "libretro/libretro.h"

#include <cstring>

#if defined(_WIN32)
#define TEST_CORE_EXPORT __declspec(dllexport)
#else
#define TEST_CORE_EXPORT __attribute__((visibility("default")))
#endif

static struct test_core_report report;
static uint8_t save_ram[TEST_CORE_SAVE_RAM_SIZE];

static retro_environment_t environment;
static retro_video_refresh_t video_refresh;
static retro_audio_sample_batch_t audio_batch;
static retro_input_poll_t input_poll;
static retro_input_state_t input_state;
static struct retro_rumble_interface rumble;
static struct retro_microphone_interface microphones;
static retro_microphone_t *microphone;

extern "C" TEST_CORE_EXPORT const struct test_core_report *test_core_report(void) { return &report; }

extern "C" TEST_CORE_EXPORT void test_core_reset(void) {
  memset(&report, 0, sizeof(report));
  memset(save_ram, 0, sizeof(save_ram));
  memset(&rumble, 0, sizeof(rumble));
  memset(&microphones, 0, sizeof(microphones));
  microphone = NULL;
}

static void copy(char *to, const char *from, size_t size) {
  if (from) {
    strncpy(to, from, size - 1);
    to[size - 1] = 0;
  }
}

static bool set_eject_state(bool ejected) {
  report.eject_calls++;
  report.disk_ejected = ejected;
  return true;
}
static bool get_eject_state(void) { return report.disk_ejected; }
static unsigned get_image_index(void) { return report.disk_index; }
static bool set_image_index(unsigned index) {
  if (!report.disk_ejected || index >= TEST_CORE_DISKS) {
    return false;
  }
  report.disk_index = index;
  return true;
}
static unsigned get_num_images(void) { return TEST_CORE_DISKS; }
static bool replace_image_index(unsigned index, const struct retro_game_info *info) { return false; }
static bool add_image_index(void) { return false; }
static bool set_initial_image(unsigned index, const char *path) { return false; }
static bool get_image_path(unsigned index, char *path, size_t len) { return false; }
static bool get_image_label(unsigned index, char *label, size_t len) { return false; }

static void keyboard_event(bool down, unsigned keycode, uint32_t character, uint16_t modifiers) {
  report.key_events++;
  report.last_key = keycode;
  report.last_key_down = down;
}

void retro_set_environment(retro_environment_t cb) { environment = cb; }
void retro_set_video_refresh(retro_video_refresh_t cb) { video_refresh = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) {}
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { input_poll = cb; }
void retro_set_input_state(retro_input_state_t cb) { input_state = cb; }

void retro_init(void) {
  report.init_calls++;

  static const struct retro_controller_description port_one[] = {
      {"Pad", RETRO_DEVICE_JOYPAD}, {"Mouse", RETRO_DEVICE_MOUSE}};
  static const struct retro_controller_description port_two[] = {
      {"Pad", RETRO_DEVICE_JOYPAD}, {"Gun", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0)}};
  static const struct retro_controller_info ports[] = {{port_one, 2}, {port_two, 2}, {NULL, 0}};
  environment(RETRO_ENVIRONMENT_SET_CONTROLLER_INFO, (void *)ports);

  const char *directory = NULL;
  if (environment(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &directory)) {
    copy(report.system_directory, directory, sizeof(report.system_directory));
  }
  directory = NULL;
  if (environment(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &directory)) {
    copy(report.save_directory, directory, sizeof(report.save_directory));
  }

  static struct retro_disk_control_ext_callback disks = {
      set_eject_state,     get_eject_state,   get_image_index, set_image_index, get_num_images,
      replace_image_index, add_image_index,   set_initial_image, get_image_path, get_image_label};
  environment(RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE, &disks);

  struct retro_keyboard_callback keyboard = {keyboard_event};
  environment(RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK, &keyboard);

  environment(RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE, &rumble);

  microphones.interface_version = RETRO_MICROPHONE_INTERFACE_VERSION;
  if (environment(RETRO_ENVIRONMENT_GET_MICROPHONE_INTERFACE, &microphones)) {
    const retro_microphone_params_t wanted = {TEST_CORE_MICROPHONE_RATE};
    microphone = microphones.open_mic(&wanted);
    report.microphone_opened = microphone != NULL;

    retro_microphone_params_t given = {0};
    microphones.get_params(microphone, &given);
    report.microphone_rate = given.rate;
    microphones.set_mic_state(microphone, true);
  }

  report.bitmasks_supported = environment(RETRO_ENVIRONMENT_GET_INPUT_BITMASKS, NULL);
}

void retro_deinit(void) {
  report.deinit_calls++;

  if (microphone) {
    microphones.close_mic(microphone);
    microphone = NULL;
  }
}

unsigned retro_api_version(void) { return RETRO_API_VERSION; }

void retro_get_system_info(struct retro_system_info *info) {
  memset(info, 0, sizeof(*info));
  info->library_name = "Firelight Test Core";
  info->library_version = "1.0";
  info->valid_extensions = "test";
}

void retro_get_system_av_info(struct retro_system_av_info *info) {
  memset(info, 0, sizeof(*info));
  info->geometry.base_width = 4;
  info->geometry.base_height = 4;
  info->geometry.max_width = 4;
  info->geometry.max_height = 4;
  info->geometry.aspect_ratio = 1.0f;
  info->timing.fps = 60.0;
  info->timing.sample_rate = 44100.0;
}

void retro_set_controller_port_device(unsigned port, unsigned device) {
  report.port_device_calls++;
  report.last_port = port;
  report.last_device = device;
}

void retro_reset(void) {}

void retro_run(void) {
  report.run_calls++;

  // Some cores poll more than once a frame
  input_poll();
  input_poll();
  report.polls += 2;
  report.joypad_a = input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A);
  report.joypad_mask = input_state(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK);

  if (rumble.set_rumble_state) {
    report.rumble_answered = rumble.set_rumble_state(0, RETRO_RUMBLE_STRONG, 40000);
  }

  struct retro_variable option = {"test_option", NULL};
  if (environment(RETRO_ENVIRONMENT_GET_VARIABLE, &option)) {
    copy(report.option_value, option.value, sizeof(report.option_value));
  }

  if (microphone) {
    int16_t heard[64];
    report.microphone_samples_read = microphones.read_mic(microphone, heard, 64);
    report.microphone_first_sample = heard[0];
  }

  static uint16_t pixels[16];
  video_refresh(pixels, 4, 4, 8);
  static int16_t samples[8];
  audio_batch(samples, 4);
}

size_t retro_serialize_size(void) { return TEST_CORE_STATE_SIZE; }

bool retro_serialize(void *data, size_t size) {
  if (size < TEST_CORE_STATE_SIZE) {
    return false;
  }
  for (size_t i = 0; i < TEST_CORE_STATE_SIZE; ++i) {
    ((uint8_t *)data)[i] = (uint8_t)(i + 1);
  }
  return true;
}

bool retro_unserialize(const void *data, size_t size) {
  report.unserialize_calls++;
  return size == TEST_CORE_STATE_SIZE;
}

void retro_cheat_reset(void) { report.cheat_reset_calls++; }

void retro_cheat_set(unsigned index, bool enabled, const char *code) {
  report.cheat_set_calls++;
  report.cheat_index = index;
  report.cheat_enabled = enabled;
  copy(report.cheat_code, code, sizeof(report.cheat_code));
}

bool retro_load_game(const struct retro_game_info *game) {
  report.load_calls++;
  if (game) {
    copy(report.game_path, game->path, sizeof(report.game_path));
    report.game_had_data = game->data != NULL || game->size != 0;
  }
  return true;
}

bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t count) { return false; }

void retro_unload_game(void) { report.unload_calls++; }

unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

void *retro_get_memory_data(unsigned id) { return id == RETRO_MEMORY_SAVE_RAM ? save_ram : NULL; }

size_t retro_get_memory_size(unsigned id) { return id == RETRO_MEMORY_SAVE_RAM ? sizeof(save_ram) : 0; }
