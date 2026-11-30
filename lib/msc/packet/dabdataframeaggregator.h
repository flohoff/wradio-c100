#ifndef DABDATAFRAMEAGGREGATOR_H
#define DABDATAFRAMEAGGREGATOR_H

#include <list>
#include <vector>
#include <memory>

#include "common/logging.h"
#include "msc/packet/dabdatapkt.h"
#include "msc/packet/dabdataframe.h"

/* EN 300 401 V2.1.1
 *
 * 5.3.2 defines a Packet Mode where individual Data Packets contain
 * an address, some sequence numbers and frame begin/end markers.
 *
 * This packet consumer should be attached to an Address Demux so only
 * packets with a defined address reach this input.
 *
 */

/* We will need to:
 * - Check packets continuity bits
 *   - Error mode - wait for FEC or firstlast begin bit
 * - Check packets CRC
 *   - If CRC fails we might get the FEC corrected packet later
 *     so we need to stop process direct packets Until:
 *     - Frame Begin Bit is set - clear state and start with next frame
 *     - FEC frames with the correct Seq Number and CRC comes in and
 *       we try to complete the frame
 * - Wait for Frame begin bit in firstlast
 */

//#define DEBUG_FRAMEAGGREGATOR 1

class DabDataFrameAggregator {
	private:
		uint8_t continuity_last;
		int	numpkts=0;
		std::vector<std::shared_ptr<DabDataPkt>>	pkts;


	public:
		std::shared_ptr<DabDataFrame>	dataframe;

		~DabDataFrameAggregator() {};
		DabDataFrameAggregator() {};

		uint8_t continuity_expected(void ) {
			return ((continuity_last+1)&0x3);
		}

		bool aggregate(void ) {
			// FIXME We want to check last packet to contain ->frame_last() == true

			dataframe=std::make_shared<DabDataFrame>(DabDataFrame());

			for (auto &pkt : pkts) {
				// CRC and continuity are checked before
				dataframe->append(pkt);
			}

			/* Header, optional extension field and CRC have to fit */
			size_t minsize=4;
			if (dataframe->size() >= minsize && dataframe->dg_has_extension())
				minsize+=2;

			if (dataframe->size() < minsize) {
				WLOG_WARNING("msc.packet", "dataFrameAggregator: Data group too short - dropping frame");
				return false;
			}

			if (dataframe->dg_has_crc() && !dataframe->dg_crc_correct()) {
				WLOG_WARNING("msc.packet", "dataFrameAggregator: Data group CRC error - dropping frame");
				for (auto &pkt : pkts)
					WLOG_TRACE("msc.packet", *pkt);
				WLOG_TRACE("msc.packet", *dataframe);
				return false;
			}

			return true;
		}

		std::shared_ptr<DabDataFrame> frame(void ) {
			return dataframe;
		}

		bool input(std::shared_ptr<DabDataPkt> pkt) {
			bool r=false;

			WLOG_TRACE("msc.packet", "Address " << pkt->address()
				<< " PktSeq " << pkt->seq()
				<< " FEC handled " << (pkt->fec_handled() ? "Yes" : "No")
				<< " CRC " << (pkt->crc_correct() ? "Valid" : "Invalid")
				<< " Continuity " << (int) pkt->continuity()
				<< " FirstLast " << (int) pkt->frame_firstlast());
			if (pkt->frame_first() || pkt->frame_oneandonly()) {
				pkts.clear();
			} else if (pkts.empty()) {
				/* Wait for the start of a frame */
				return false;
			} else if (pkt->continuity() != continuity_expected()) {
				WLOG_WARNING("msc.packet", "dataFrameAggregator: Continuity gap - dropping frame");
				pkts.clear();
				return false;
			}

			continuity_last=pkt->continuity();
			pkts.push_back(pkt);

			if (pkt->frame_last() || pkt->frame_oneandonly()) {
				r=aggregate();
				pkts.clear();
			}

			return r;
		}
};

#endif
