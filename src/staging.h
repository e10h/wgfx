#pragma once

#include "context.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace wgfx
{
	class StagingRing
	{
	public:
		static constexpr size_t kDefaultChunkSize = 4 * 1024 * 1024; // 4 MiB
		static constexpr size_t kMaxCachedFreeChunks = 4;

		StagingRing();
		~StagingRing();

		// Stage a buffer upload into mapped GPU-visible staging memory.
		// Copies are recorded on the next flush() before render/compute passes.
		void upload(const Buffer& dst, uint64_t dstOffset, const void* data, size_t size);

		// Drop any queued copies targeting a buffer that is about to be destroyed.
		void discardDestination(const Buffer& dst);

		// Unmap used staging chunks and encode CopyBufferToBuffer commands.
		void flush(CommandEncoder& enc);

		// Begin asynchronous re-mapping of chunks after queue.Submit().
		void onSubmitted();

		// Release all staging buffers.
		void shutdown();

	private:
		struct Chunk
		{
			Buffer buffer;
			size_t size = 0;
			size_t used = 0;
			void* mapped = nullptr;
		};

		struct PendingCopy
		{
			Buffer dst;
			uint64_t dstOffset = 0;
			Buffer src;
			uint64_t srcOffset = 0;
			uint64_t size = 0;
		};

		struct PoolState
		{
			bool alive = true;
			std::vector<std::shared_ptr<Chunk>> freeChunks;
			std::vector<std::shared_ptr<Chunk>> mappingChunks;
		};

		std::shared_ptr<Chunk> acquireChunk(size_t minSize);

		std::shared_ptr<PoolState> state_;
		std::shared_ptr<Chunk> activeChunk_;
		std::vector<std::shared_ptr<Chunk>> pendingUnmapChunks_;
		std::vector<std::shared_ptr<Chunk>> submittedChunks_;
		std::vector<PendingCopy> pendingCopies_;
	};

	inline StagingRing stagingRing;
}
