#ifndef FIRELIGHT_TEST_CORE_REPORT_H
#define FIRELIGHT_TEST_CORE_REPORT_H

#include <stdint.h>

struct test_core_report {
  int init_calls;
  int deinit_calls;
  int load_calls;
  int unload_calls;
  int run_calls;

  char system_directory[512];
  char save_directory[512];
  char game_path[512];
  int game_had_data;
  char option_value[64];

  int bitmasks_supported;
  int polls;
  int16_t joypad_a;
  int16_t joypad_mask;

  int port_device_calls;
  unsigned last_port;
  unsigned last_device;

  int rumble_answered;

  int cheat_set_calls;
  unsigned cheat_index;
  int cheat_enabled;
  char cheat_code[64];
  int cheat_reset_calls;

  int key_events;
  unsigned last_key;
  int last_key_down;

  unsigned disk_index;
  int eject_calls;
  int disk_ejected;
  int unserialize_calls;

  int microphone_opened;
  unsigned microphone_rate;
  int microphone_samples_read;
  int16_t microphone_first_sample;
};

#define TEST_CORE_SAVE_RAM_SIZE 32
#define TEST_CORE_STATE_SIZE 16
#define TEST_CORE_DISKS 3
#define TEST_CORE_MICROPHONE_RATE 47605

#endif
