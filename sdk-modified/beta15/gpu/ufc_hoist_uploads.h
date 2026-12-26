#pragma once
/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2022 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * Shared memory upload hoisting before Vulkan render passes (Item A1).
 * Adapted from nlwstein/skullburglar (0003-vulkan-hoist-shared-memory-uploads,
 * BSD 3-Clause) with comparative reference to Dyotson/RecompiledHaloReach
 * (MIT) for UFC3MONS custom VulkanCommandProcessor + VulkanSharedMemory.
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include <rex/assert.h>
#include <rex/cvar.h>
#include <rex/graphics/register_file.h>
#include <rex/graphics/vulkan/command_processor.h>
#include <rex/graphics/vulkan/deferred_command_buffer.h>
#include <rex/graphics/vulkan/shader.h>
#include <rex/graphics/vulkan/shared_memory.h>
#include <rex/logging.h>
#include <rex/math.h>
#include <rex/memory.h>
#include <rex/ui/vulkan/upload_buffer_pool.h>
#include <rex/ui/vulkan/util.h>

REXCVAR_DECLARE(bool, ufc_hoist_shared_memory_uploads);

namespace rex::graphics::vulkan::ufc_hoist_auditor {

enum class AccessKind : uint8_t {
  kVertexFetch = 0,
  kIndexDma = 1,
  kMemExport = 2,
};

struct DrawRangeAccess {
  uint32_t start_byte = 0;
  uint32_t end_byte = 0;
  uint32_t draw_in_pass = 0;
  size_t stream_pos = 0;
  AccessKind kind = AccessKind::kVertexFetch;
};

struct CandidateHoistCopy {
  uint32_t dst_start_byte = 0;
  uint32_t dst_end_byte = 0;
  size_t orig_stream_pos = 0;
  uint32_t draws_before_copy = 0;
};

struct AuditorState {
  bool in_pass = false;
  size_t pass_start_stream_pos = 0;
  uint32_t draws_in_pass = 0;
  std::vector<DrawRangeAccess> pass_draw_accesses;
  std::vector<CandidateHoistCopy> pass_candidate_copies;

  uint64_t audited_passes = 0;
  uint64_t audited_draws = 0;
  uint64_t audited_draw_ranges = 0;
  uint64_t audited_copies = 0;
  uint64_t violations = 0;
  uint64_t byte_violations = 0;
};

AuditorState& GetAuditorState();
void OnBeginPass(size_t stream_pos);
void RecordDrawDirectFromRegs(const RegisterFile& regs, const VulkanShader* vertex_shader,
                              const VulkanShader* pixel_shader, size_t current_stream_pos);
void RecordCandidateCopy(uint32_t dst_offset_bytes, uint32_t size_bytes, size_t current_stream_pos);
void AuditInsertedBatch(size_t hoist_point_offset);

}  // namespace rex::graphics::vulkan::ufc_hoist_auditor

namespace rex::graphics::vulkan::ufc_hoist {

enum class VerifyKind : uint8_t {
  kOff = 0,
  kNormal = 1,
  kPositiveControl = 2,
};

struct HoistedCopyBatch {
  VkBuffer src_buffer = VK_NULL_HANDLE;
  std::vector<VkBufferCopy> regions;
};

struct VerifyPageExpectation {
  uint32_t page = 0;
  bool was_read_before_hoist = false;
  bool is_positive_control = false;
  std::array<uint8_t, 4096> expected{};
};

struct SubmissionVerifyEntry {
  uint32_t page = 0;
  uint32_t readback_offset = 0;
  bool was_read_before_hoist = false;
  bool is_positive_control = false;
  std::array<uint8_t, 4096> expected{};
};

struct RestoreCopy {
  VkBuffer src_buffer = VK_NULL_HANDLE;
  VkBufferCopy region{};
};

struct State {
  VulkanCommandProcessor* current_cp = nullptr;
  bool in_pass = false;
  bool pass_started_with_read = false;
  size_t hoist_point_offset = 0;
  uint32_t pause_depth = 0;

  VkBuffer shared_memory_buffer = VK_NULL_HANDLE;
  VkPipelineStageFlags guest_shader_pipeline_stages = 0;

  // 131,072 pages of 4 KB (512 MB shared memory) -> 2048 x uint64_t (16 KB).
  std::array<uint64_t, 2048> read_pages{};

  std::vector<HoistedCopyBatch> hoisted_batches;
  std::unique_ptr<DeferredCommandBuffer> hoist_dcb;

  // Metrics
  uint64_t total_hoisted_uploads = 0;
  uint64_t total_hoisted_pages = 0;
  uint64_t total_hoisted_bytes = 0;
  uint64_t total_passes_with_hoist = 0;
  uint64_t total_blocked_read_hazard = 0;
  uint64_t total_unhoisted_in_pass = 0;
  uint64_t frames_logged = 0;

  // Per-frame GPU Commands CPU timing
  std::chrono::steady_clock::time_point frame_cpu_start{};
  uint64_t frame_fence_wait_ns = 0;
  uint64_t frame_hoist_insert_ns = 0;
  uint64_t frame_thread_cycles_start = 0;
  uint32_t frame_hoisted_passes = 0;
  uint32_t frame_inserted_words = 0;

  // Verification & GPU Readback Proof state (active only when UFC_HOIST_VERIFY is set)
  std::vector<uint8_t> shadow_ram;
  std::vector<uint32_t> pass_first_read_pages;
  std::unordered_map<uint32_t, std::array<uint8_t, 4096>> pass_first_read_shadow;
  std::vector<VerifyPageExpectation> pass_verify_pages;
  std::vector<RestoreCopy> pass_restore_copies;
  std::vector<SubmissionVerifyEntry> submission_verify_entries;

  static constexpr VkDeviceSize kVerifyReadbackBufferSize = 8 * 1024 * 1024;
  VkBuffer verify_readback_buffer = VK_NULL_HANDLE;
  VkDeviceMemory verify_readback_memory = VK_NULL_HANDLE;
  uint32_t verify_readback_memory_type = UINT32_MAX;
  VkDeviceSize verify_readback_memory_size = 0;
  uint8_t* verify_readback_mapping = nullptr;
  uint32_t verify_readback_cursor = 0;

  bool positive_injected_ever = false;
  uint64_t positive_injected_count = 0;
  uint64_t verify_submissions = 0;
  uint64_t verify_pages_checked = 0;
  uint64_t verify_bytes_checked = 0;
  uint64_t verify_gpu_mismatches = 0;
  uint64_t verify_logic_hazards_caught = 0;
};

State& GetState();
VerifyKind GetVerifyKind();
bool VerifyEnabled();
bool IsEnabled();

struct ScopedPause {
  bool active_;
  explicit ScopedPause(bool active = true) : active_(active) {
    if (active_) {
      ++GetState().pause_depth;
    }
  }
  void Release() {
    if (active_) {
      auto& s = GetState();
      assert_true(s.pause_depth > 0);
      --s.pause_depth;
      active_ = false;
    }
  }
  ~ScopedPause() {
    Release();
  }
  ScopedPause(const ScopedPause&) = delete;
  ScopedPause& operator=(const ScopedPause&) = delete;
};

void MarkRangeRead(uint32_t start_bytes, uint32_t length_bytes);
void MarkAllPagesRead();

void UpdateShadowRamChunk(uint32_t phys_addr_bytes, const uint8_t* uploaded_data,
                          size_t size_bytes);

bool CanHoistUpload(VulkanCommandProcessor& cp,
                    const std::vector<std::pair<uint32_t, uint32_t>>& upload_page_ranges,
                    uint32_t page_size_log2, bool usage_is_clean_read,
                    VkBuffer shared_memory_buffer,
                    VkPipelineStageFlags guest_shader_pipeline_stages);

void RecordHoistedCopy(VkBuffer src_buffer, const VkBufferCopy& copy_region);

void FinishHoistedUpload(VulkanCommandProcessor& cp, memory::Memory& mem,
                         ui::vulkan::VulkanUploadBufferPool* upload_pool,
                         const std::vector<std::pair<uint32_t, uint32_t>>& upload_page_ranges,
                         uint32_t page_size_log2);

void OnBeginRenderPass(VulkanCommandProcessor& cp, bool pass_started_with_read);
void OnBeforeEndRenderPass(VulkanCommandProcessor& cp);
void OnAfterEndRenderPass(VulkanCommandProcessor& cp);
void OnSubmissionVerifyReadback(VulkanCommandProcessor& cp, VkFence fence);
void OnFrameBeginCpu(uint64_t frame_index);
void OnFrameAddFenceWaitNs(uint64_t wait_ns);
void OnFrameEnd(VulkanCommandProcessor& cp, uint64_t frame_index);
void OnShutdown(VulkanCommandProcessor& cp);

}  // namespace rex::graphics::vulkan::ufc_hoist
