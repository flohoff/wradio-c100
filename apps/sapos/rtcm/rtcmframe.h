#ifndef RTCMFRAME_H
#define RTCMFRAME_H

#include <algorithm>
#include <cstdint>
#include <vector>
#include <iostream>
#include <memory>

#include "common/logging.h"
#include "common/hexdump.hpp"

#define RTCM_PREAMBLE	0xd3

extern "C" {
    #include "rtcm/crc24q.h"
}

class RtcmFrame {
	private:
		std::vector<uint8_t>	buffer;
	public:

	inline void append(uint8_t *framebuffer, std::size_t len) {
		for(int i=0;i<len;i++)
			buffer.push_back((uint8_t) framebuffer[i]);
	}

	void clear(void ) {
		buffer.clear();
	}

	size_t buffersize(void ) const {
		return buffer.size();
	}

#define RTCM_CRC_BYTES	3
#define RTCM_HDR_BYTES	3

	/* Frame length including header and CRC - needs RTCM_HDR_BYTES */
	static size_t frameLength(const uint8_t *hdr) {
		size_t payload=((hdr[1]&0x3)<<8)|hdr[2];
		return payload+RTCM_HDR_BYTES+RTCM_CRC_BYTES;
	}

	/* 0 if the header is incomplete */
	size_t length(void ) const {
		return buffer.size() < RTCM_HDR_BYTES ? 0 : frameLength(buffer.data());
	}

	std::size_t size(void ) {
		return buffer.size();
	}

	uint8_t *data(void ) {
		return buffer.data();
	}

	bool crc_valid(void ) const {
		size_t len=length();
		return len && buffer.size() >= len && crc24q_check(buffer.data(), len);
	}

	/*
	 * Remove and return the next frame with a valid CRC, skipping anything
	 * else. Returns nullptr if more data is needed.
	 */
	std::shared_ptr<RtcmFrame> nextFrame(void ) {
		std::shared_ptr<RtcmFrame>	frame;
		size_t	start=0;
		size_t	len=0;
		/* First position which may become a frame with more data */
		size_t	keep=buffer.size();

		for(;start<buffer.size();start++) {
			if (buffer[start] != RTCM_PREAMBLE)
				continue;

			size_t avail=buffer.size()-start;

			/* 6 reserved bits are zero */
			if (avail > 1 && (buffer[start+1] & 0xfc))
				continue;

			/* Incomplete - but a complete frame may still follow */
			if (avail < RTCM_HDR_BYTES || avail < frameLength(&buffer[start])) {
				keep=std::min(keep, start);
				continue;
			}

			len=frameLength(&buffer[start]);
			if (crc24q_check(&buffer[start], len)) {
				frame=std::make_shared<RtcmFrame>();
				frame->append(&buffer[start], len);
				break;
			}
		}

		size_t skipped=frame ? start : keep;
		if (skipped)
			WLOG_WARNING("rtcm", "RtcmFrame: Skipped " << skipped << " invalid bytes");

		buffer.erase(buffer.begin(), buffer.begin()+skipped+(frame ? len : 0));

		return frame;
	}

	friend std::ostream& operator<<(std::ostream& out, const RtcmFrame &frame) {
		return out
			<< "First Frame Length " << frame.length()
			<< " Buffer length " << frame.buffer.size()
			<< " CRC valid " << std::boolalpha << frame.crc_valid()
			<< std::endl
			<< Hexdump((const void *) frame.buffer.data(), frame.buffer.size())
			<< std::endl;
	}
};

std::ostream& operator<<(std::ostream& out, const RtcmFrame &frame);

#endif
