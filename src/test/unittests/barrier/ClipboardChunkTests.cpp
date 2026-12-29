/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2015-2016 Symless Ltd.
 *
 * This package is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * found in the file LICENSE that should have accompanied this file.
 *
 * This package is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "barrier/ClipboardChunk.h"
#include "barrier/protocol_types.h"
#include "barrier/ProtocolUtil.h"
#include "io/IStream.h"
#include "io/StreamBuffer.h"
#include <algorithm>
#include <cstring>

#include "test/global/gtest.h"

TEST(ClipboardChunkTests, start_formatStartChunk)
{
    ClipboardID id = 0;
    UInt32 sequence = 0;
    String mockDataSize("10");
    ClipboardChunk* chunk = ClipboardChunk::start(id, sequence, mockDataSize);

    EXPECT_EQ(id, chunk->m_chunk[0]);
    EXPECT_EQ(sequence, (UInt32)chunk->m_chunk[1]);
    EXPECT_EQ(kDataStart, chunk->m_chunk[5]);
    EXPECT_EQ('1', chunk->m_chunk[6]);
    EXPECT_EQ('0', chunk->m_chunk[7]);
    EXPECT_EQ('\0', chunk->m_chunk[8]);

    delete chunk;
}

TEST(ClipboardChunkTests, data_formatDataChunk)
{
    ClipboardID id = 0;
    UInt32 sequence = 1;
    String mockData("mock data");
    ClipboardChunk* chunk = ClipboardChunk::data(id, sequence, mockData);

    EXPECT_EQ(id, chunk->m_chunk[0]);
    EXPECT_EQ(sequence, (UInt32)chunk->m_chunk[1]);
    EXPECT_EQ(kDataChunk, chunk->m_chunk[5]);
    EXPECT_EQ('m', chunk->m_chunk[6]);
    EXPECT_EQ('o', chunk->m_chunk[7]);
    EXPECT_EQ('c', chunk->m_chunk[8]);
    EXPECT_EQ('k', chunk->m_chunk[9]);
    EXPECT_EQ(' ', chunk->m_chunk[10]);
    EXPECT_EQ('d', chunk->m_chunk[11]);
    EXPECT_EQ('a', chunk->m_chunk[12]);
    EXPECT_EQ('t', chunk->m_chunk[13]);
    EXPECT_EQ('a', chunk->m_chunk[14]);
    EXPECT_EQ('\0', chunk->m_chunk[15]);

    delete chunk;
}

TEST(ClipboardChunkTests, end_formatDataChunk)
{
    ClipboardID id = 1;
    UInt32 sequence = 1;
    ClipboardChunk* chunk = ClipboardChunk::end(id, sequence);

    EXPECT_EQ(id, chunk->m_chunk[0]);
    EXPECT_EQ(sequence, (UInt32)chunk->m_chunk[1]);
    EXPECT_EQ(kDataEnd, chunk->m_chunk[5]);
    EXPECT_EQ('\0', chunk->m_chunk[6]);

    delete chunk;
}

namespace {

class MemoryStream : public barrier::IStream {
public:
    void close() override {}
    UInt32 read(void* buffer, UInt32 n) override
    {
        UInt32 avail = std::min(n, m_buf.getSize());
        if (avail > 0) {
            if (buffer != nullptr) {
                std::memcpy(buffer, m_buf.peek(avail), avail);
            }
            m_buf.pop(avail);
        }
        return avail;
    }
    void write(const void* buffer, UInt32 n) override { m_buf.write(buffer, n); }
    void flush() override {}
    void shutdownInput() override {}
    void shutdownOutput() override {}
    void* getEventTarget() const override { return const_cast<MemoryStream*>(this); }
    bool isReady() const override { return m_buf.getSize() > 0; }
    UInt32 getSize() const override { return m_buf.getSize(); }

private:
    StreamBuffer m_buf;
};

void writeChunkPayload(MemoryStream& stream, ClipboardID id, UInt32 seq, UInt8 mark, const String& payload)
{
    ProtocolUtil::writef(&stream, kMsgDClipboard + 4, id, seq, mark, &payload);
}

} // namespace

TEST(ClipboardChunkTests, assemble_interleavedClipboardIdsDoNotClobber)
{
    MemoryStream stream;
    String cache0;
    String cache1;
    ClipboardID id = 0;
    UInt32 seq = 0;

    writeChunkPayload(stream, kClipboardClipboard, 1, kDataStart, "5");
    EXPECT_EQ(kStart, ClipboardChunk::assemble(&stream, cache0, id, seq));
    EXPECT_EQ(kClipboardClipboard, id);

    writeChunkPayload(stream, kClipboardSelection, 2, kDataStart, "3");
    EXPECT_EQ(kStart, ClipboardChunk::assemble(&stream, cache1, id, seq));
    EXPECT_EQ(kClipboardSelection, id);

    writeChunkPayload(stream, kClipboardClipboard, 1, kDataChunk, "hello");
    EXPECT_EQ(kNotFinish, ClipboardChunk::assemble(&stream, cache0, id, seq));

    writeChunkPayload(stream, kClipboardSelection, 2, kDataChunk, "xyz");
    EXPECT_EQ(kNotFinish, ClipboardChunk::assemble(&stream, cache1, id, seq));

    writeChunkPayload(stream, kClipboardClipboard, 1, kDataEnd, "");
    EXPECT_EQ(kFinish, ClipboardChunk::assemble(&stream, cache0, id, seq));
    EXPECT_EQ("hello", cache0);

    writeChunkPayload(stream, kClipboardSelection, 2, kDataEnd, "");
    EXPECT_EQ(kFinish, ClipboardChunk::assemble(&stream, cache1, id, seq));
    EXPECT_EQ("xyz", cache1);
}

TEST(ClipboardChunkTests, assemble_rejectsOversizedClipboard)
{
    MemoryStream stream;
    String cache;
    ClipboardID id = 0;
    UInt32 seq = 0;

    const String hugeSize = std::to_string(ClipboardChunk::kMaxClipboardSize + 1);
    writeChunkPayload(stream, kClipboardClipboard, 1, kDataStart, hugeSize);
    EXPECT_EQ(kError, ClipboardChunk::assemble(&stream, cache, id, seq));
}
