#ifndef USB_HPP
#define USB_HPP

#include <vector>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "common/logging.h"
#include "libusb-1.0/libusb.h"
#include "common/hexdump.hpp"

class USB {
	public:

	class Device;

	struct Info {
		std::shared_ptr<libusb_device> device;
		unsigned bus;
		unsigned address;
		int endpoints;
	};

	USB() {
		libusb_init(NULL);
		//libusb_set_debug(NULL, 255);
	}

	std::vector<Info> list(uint16_t vendor, uint16_t product) {
		libusb_device **list;
		ssize_t num=libusb_get_device_list(NULL, &list);
		if (num < 0)
			throw std::runtime_error(std::string("Unable to list usb devices: ")
					+ libusb_strerror((libusb_error)num));

		/* Frees the list on return or throw */
		auto free_list=[](libusb_device **l) { libusb_free_device_list(l, 1); };
		std::unique_ptr<libusb_device *, decltype(free_list)> devices(list, free_list);

		std::vector<Info> found;
		for (ssize_t i=0;i<num;i++) {
			struct libusb_device_descriptor desc;
			struct libusb_config_descriptor *config;

			libusb_device *dev = list[i];
			libusb_get_device_descriptor(dev, &desc);

			if (desc.idVendor != vendor || desc.idProduct != product)
				continue;

			/* Fails if it just vanished */
			if (libusb_get_config_descriptor(dev, 0, &config))
				continue;

			int endpoints=0;
			if (config->bNumInterfaces && config->interface[0].num_altsetting)
				endpoints=config->interface[0].altsetting[0].bNumEndpoints;
			libusb_free_config_descriptor(config);

			found.push_back(Info{
					std::shared_ptr<libusb_device>(libusb_ref_device(dev), libusb_unref_device),
					libusb_get_bus_number(dev),
					libusb_get_device_address(dev),
					endpoints});
		}

		return found;
	};
};

class USB::Device {
	private:
		static const int INTERFACE=0;

		libusb_device_handle		*handle;

		static std::string error(const char *action, struct libusb_device *dev, int r) {
			char node[32];
			snprintf(node, sizeof(node), "/dev/bus/usb/%03u/%03u",
					libusb_get_bus_number(dev),
					libusb_get_device_address(dev));

			std::string msg=std::string("Unable to ") + action + " " + node
				+ ": " + libusb_strerror((libusb_error)r);
			if (r == LIBUSB_ERROR_ACCESS)
				msg+=" - need write access, check udev rules";
			if (r == LIBUSB_ERROR_BUSY)
				msg+=" - in use by another program or driver";

			return msg;
		}
	public:

	Device(struct libusb_device *dev) {
		int r=libusb_open(dev, &handle);
		if (r)
			throw std::runtime_error(error("open", dev, r));

		/* Not supported everywhere - claiming reports a bound driver */
		libusb_set_auto_detach_kernel_driver(handle, 1);

		r=libusb_claim_interface(handle, INTERFACE);
		if (r) {
			libusb_close(handle);
			throw std::runtime_error(error("claim", dev, r));
		}
	}

	~Device() {
		libusb_release_interface(handle, INTERFACE);
		libusb_close(handle);
	}

	Device(const Device &)=delete;
	Device &operator=(const Device &)=delete;

	int bulk(int endpoint, std::vector<uint8_t> &buffer, unsigned int timeout) {
		int transferred;
		int r=libusb_bulk_transfer(handle, endpoint, buffer.data(), buffer.size(), &transferred, timeout*10);
		if (!r)
			return r;
		return transferred;
	}

	int bulk_write(int endpoint, std::vector<uint8_t> &buffer, unsigned int timeout) {
		int transferred;
		int r=libusb_bulk_transfer(handle, endpoint, buffer.data(), buffer.size(), &transferred, timeout*10);
		WLOG_TRACE("usb", "USB::bulk_write" << std::endl << Hexdump(buffer.data(), buffer.size()));
		if (r)
			return r;
		return transferred;
	}

	int bulk_read(int endpoint, std::vector<uint8_t> &buffer, unsigned int timeout) {
		int transferred;
		int r=libusb_bulk_transfer(handle, endpoint, buffer.data(), buffer.size(), &transferred, timeout*10);
		if (r) {
			WLOG_TRACE("usb", "bulk_read failed: " << libusb_error_name(r));
			return r;
		}
		buffer.resize(transferred);
		WLOG_TRACE("usb", "USB::bulk_read" << std::endl << Hexdump(buffer.data(), buffer.size()));
		return transferred;
	}
};

#endif
