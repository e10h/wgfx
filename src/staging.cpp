#include "staging.h"

#include <algorithm>
#include <cstring>

namespace wgfx
{
	namespace
	{
		size_t alignUp(size_t value, size_t alignment)
		{
			return (value + alignment - 1) & ~(alignment - 1);
		}
	}

	StagingRing::StagingRing() : state_(std::make_shared<PoolState>()) {}

	StagingRing::~StagingRing()
	{
		if (state_)
			state_->alive = false;
	}

	std::shared_ptr<StagingRing::Chunk> StagingRing::acquireChunk(size_t minSize)
	{
		const size_t required = alignUp(minSize, 16);

		// Prefer reusing an already-mapped free chunk that fits.
		for (auto it = state_->freeChunks.begin(); it != state_->freeChunks.end(); ++it)
		{
			if ((*it)->size >= required && (*it)->mapped != nullptr)
			{
				auto chunk = std::move(*it);
				state_->freeChunks.erase(it);
				chunk->used = 0;
				return chunk;
			}
		}

		const size_t chunkSize = std::max(kDefaultChunkSize, alignUp(required, 4096));
		auto chunk = std::make_shared<Chunk>();
		chunk->size = chunkSize;
		chunk->used = 0;

		BufferDescriptor desc = {};
		desc.label = "wgfx staging chunk";
		desc.size = chunkSize;
		desc.usage = BufferUsage::MapWrite | BufferUsage::CopySrc;
		desc.mappedAtCreation = true;

		chunk->buffer = device.CreateBuffer(&desc);
		if (chunk->buffer)
			chunk->mapped = chunk->buffer.GetMappedRange(0, chunkSize);
		return chunk;
	}

	void StagingRing::upload(const Buffer& dst, uint64_t dstOffset, const void* data, size_t size)
	{
		if (!dst || !data || size == 0)
			return;

		const size_t copySize = alignUp(size, 4);

		auto writeFallback = [&]() {
			if (copySize == size)
			{
				queue.WriteBuffer(dst, dstOffset, data, copySize);
			}
			else
			{
				std::vector<uint8_t> padded(copySize, 0);
				std::memcpy(padded.data(), data, size);
				queue.WriteBuffer(dst, dstOffset, padded.data(), copySize);
			}
		};

		// If a render pass is currently active on the shared encoder, CopyBufferToBuffer
		// cannot be recorded on it yet; fall back to queue.WriteBuffer safely.
		if (!device || renderPass != nullptr)
		{
			writeFallback();
			return;
		}

		const size_t slotSize = alignUp(copySize, 16);
		if (!activeChunk_ || activeChunk_->mapped == nullptr || activeChunk_->used + slotSize > activeChunk_->size)
		{
			if (activeChunk_)
			{
				if (activeChunk_->used > 0)
					pendingUnmapChunks_.push_back(std::move(activeChunk_));
				else if (activeChunk_->mapped != nullptr &&
				         activeChunk_->size == kDefaultChunkSize &&
				         state_->freeChunks.size() < kMaxCachedFreeChunks)
					state_->freeChunks.push_back(std::move(activeChunk_));
				else
					activeChunk_.reset();
			}
			activeChunk_ = acquireChunk(slotSize);
		}

		if (!activeChunk_ || activeChunk_->mapped == nullptr)
		{
			writeFallback();
			return;
		}

		const uint64_t srcOffset = activeChunk_->used;
		auto* dstBytes = static_cast<uint8_t*>(activeChunk_->mapped) + srcOffset;
		std::memcpy(dstBytes, data, size);
		if (copySize > size)
			std::memset(dstBytes + size, 0, copySize - size);

		activeChunk_->used += slotSize;
		pendingCopies_.push_back(PendingCopy{
			dst,
			dstOffset,
			activeChunk_->buffer,
			srcOffset,
			copySize
		});
	}

	void StagingRing::discardDestination(const Buffer& dst)
	{
		if (!dst || pendingCopies_.empty())
			return;

		WGPUBuffer raw = dst.Get();
		pendingCopies_.erase(
			std::remove_if(
				pendingCopies_.begin(),
				pendingCopies_.end(),
				[raw](const PendingCopy& copy) { return copy.dst.Get() == raw; }),
			pendingCopies_.end());
	}

	void StagingRing::flush(CommandEncoder& enc)
	{
		if (!enc || pendingCopies_.empty())
			return;

		if (activeChunk_ && activeChunk_->used > 0)
			pendingUnmapChunks_.push_back(std::move(activeChunk_));

		for (auto& chunk : pendingUnmapChunks_)
		{
			if (chunk && chunk->mapped != nullptr)
			{
				chunk->buffer.Unmap();
				chunk->mapped = nullptr;
			}
			if (chunk)
				submittedChunks_.push_back(std::move(chunk));
		}
		pendingUnmapChunks_.clear();

		for (const auto& copy : pendingCopies_)
		{
			enc.CopyBufferToBuffer(copy.src, copy.srcOffset, copy.dst, copy.dstOffset, copy.size);
		}
		pendingCopies_.clear();
	}

	void StagingRing::onSubmitted()
	{
		if (submittedChunks_.empty())
			return;

		auto chunks = std::move(submittedChunks_);
		submittedChunks_.clear();

		for (auto& chunk : chunks)
		{
			if (!chunk || !chunk->buffer)
				continue;

			state_->mappingChunks.push_back(chunk);
			std::shared_ptr<PoolState> pool = state_;
			std::shared_ptr<Chunk> captured = chunk;

			chunk->buffer.MapAsync(
				MapMode::Write,
				0,
				chunk->size,
#ifdef __EMSCRIPTEN__
				CallbackMode::AllowSpontaneous,
#else
				CallbackMode::AllowProcessEvents,
#endif
				[pool, captured](MapAsyncStatus status, StringView) {
					if (!pool->alive)
						return;

					auto it = std::find(pool->mappingChunks.begin(), pool->mappingChunks.end(), captured);
					if (it != pool->mappingChunks.end())
						pool->mappingChunks.erase(it);

					if (status == MapAsyncStatus::Success)
					{
						if (captured->size <= 32 * 1024 * 1024 && pool->freeChunks.size() < kMaxCachedFreeChunks)
						{
							captured->mapped = captured->buffer.GetMappedRange(0, captured->size);
							captured->used = 0;
							pool->freeChunks.push_back(captured);
						}
						else
						{
							captured->buffer.Unmap();
							captured->buffer.Destroy();
						}
					}
					else
					{
						captured->buffer.Destroy();
					}
				});
		}
	}

	void StagingRing::shutdown()
	{
		pendingCopies_.clear();
		if (activeChunk_ && activeChunk_->buffer)
			activeChunk_->buffer.Destroy();
		activeChunk_.reset();

		for (auto& c : pendingUnmapChunks_)
			if (c && c->buffer) c->buffer.Destroy();
		pendingUnmapChunks_.clear();

		for (auto& c : submittedChunks_)
			if (c && c->buffer) c->buffer.Destroy();
		submittedChunks_.clear();

		if (state_)
		{
			state_->alive = false;
			for (auto& c : state_->freeChunks)
				if (c && c->buffer) c->buffer.Destroy();
			state_->freeChunks.clear();
			state_->mappingChunks.clear();
		}
	}
}
