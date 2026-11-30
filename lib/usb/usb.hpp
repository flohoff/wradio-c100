#ifndef USB_HPP
#define USB_HPP

#include <vector>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "libusb-1.0/libusb.h"
#include "common/hexdump.hpp"

class USB {
	public:

	class Device;

	USB() {
		libusb_init(NULL);
		//libusb_set_debug(NULL, 255);
	}

	std::shared_ptr<USB::Device> device_by_vendprod(uint16_t vendor, uint16_t product) {
		libusb_device **list;
		ssize_t num=libusb_get_device_list(NULL, &list);
		if (num < 0)
			throw std::runtime_error(std::string("Unable to list usb devices: ")
					+ libusb_strerror((libusb_error)num));

		/* Frees the list on return or throw */
		auto free_list=[](libusb_device **l) { libusb_free_device_list(l, 1); };
		std::unique_ptr<libusb_device *, decltype(free_list)> devices(list, free_list);

		for (ssize_t i=0;i<num;i++) {
			struct libusb_device_descriptor desc;

			libusb_device *dev = list[i];
			libusb_get_device_descriptor(dev, &desc);

			if (desc.idVendor == vendor
					&& desc.idProduct == product) {

				return std::make_shared<USB::Device>(dev);
			}
		}

		return nullptr;
	};
};

class USB::Device {
	private:
		libusb_device_handle		*handle;
	public:

	Device(struct libusb_device *dev) {
		int r=libusb_open(dev, &handle);

		if (r) {
			char node[32];
			snprintf(node, sizeof(node), "/dev/bus/usb/%03u/%03u",
					libusb_get_bus_number(dev),
					libusb_get_device_address(dev));

			std::string msg=std::string("Unable to open ") + node
				+ ": " + libusb_strerror((libusb_error)r);
			if (r == LIBUSB_ERROR_ACCESS)
				msg+=" - need write access, check udev rules";

			throw std::runtime_error(msg);
		}
	}

	~Device() {
		libusb_close(handle);
	}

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
#ifdef DEBUG_USB
		std::cout << "USB::bulk_write" << std::endl << Hexdump(buffer.data(), buffer.size()) << std::endl;
#endif
		if (r)
			return r;
		return transferred;
	}

	int bulk_read(int endpoint, std::vector<uint8_t> &buffer, unsigned int timeout) {
		int transferred;
		int r=libusb_bulk_transfer(handle, endpoint, buffer.data(), buffer.size(), &transferred, timeout*10);
		if (r)
			return r;
		buffer.resize(transferred);
#ifdef DEBUG_USB
		std::cout << "USB::bulk_read" << std::endl << Hexdump(buffer.data(), buffer.size()) << std::endl;
#endif
		return transferred;
	}
};

#endif
