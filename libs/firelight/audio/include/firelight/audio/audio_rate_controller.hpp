#pragma once

namespace firelight::audio {

/// Nudges the playback rate to keep the audio sink buffer near half full. Useful when the source clock and the target
/// clock don't agree exactly
class AudioRateController {
public:
  /// The most the rate may be pulled either way, as a fraction of the output rate. Leaves room for real clock
  /// mismatches while stopping a buffer in trouble from bending the pitch far
  static constexpr double MAX_CORRECTION = 0.02;

  /// How hard the smoothed error pushes the rate as a fraction of the output rate at full-scale error. Half a percent
  /// is about eight cents of pitch which should be inaudible
  static constexpr double PROPORTIONAL_GAIN = 0.005;

  /// How much audio the occupancy is averaged over, as a multiple of the sink's capacity. Some cores deliver uneven
  /// batches (mupen alternates roughly 500 and 30 frames), so this avoids wobbling
  static constexpr double SMOOTHING_BUFFERS = 12.0;

  /// How much audio the standing correction takes to cover its full range, as a multiple of the sink's capacity.
  /// A proportional term alone can only hold a clock mismatch by sitting off target (a device 0.6% out parks the
  /// buffer at 65%), so this term learns the mismatch instead and lets the buffer return to half full. Slow so it
  /// doesn't fight the proportional term
  static constexpr double INTEGRAL_BUFFERS = 200.0;

  /// Returns how much to stretch or shorten this call's audio, as a fraction of the output rate. Positive when the
  /// buffer is draining, negative when it's filling. Returns that instead of a sample count because fixed sample
  /// amounts on small batches would distort them too much
  ///
  /// @param framesThisCall How much audio this call carries, in frames at the sink's rate
  double computeCompensation(int usedBytes, int bufferCapacityBytes, int framesThisCall);

  /// Forgets the smoothed level and the learned correction. Call it when the buffer or device is recreated, so
  /// history from the old one doesn't steer the new one
  void reset();

private:
  /// Smoothed occupancy in bytes. Negative until the first reading, so that reading seeds the average instead of
  /// being averaged against zero
  double m_averageUsedBytes = -1.0;

  /// The learned clock mismatch. Kept apart from the proportional term so it persists once the buffer is back on
  /// target
  double m_standingCorrection = 0.0;
};
} // namespace firelight::audio