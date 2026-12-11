// AUX

#include <cppmain.h>
#include <cpphal.h>
#include "usb_device.h"

#include <memory>
#include <array>

#include "stdio.h"
#include "stdint.h"
#include "string.h"
#include "usbd_cdc_if.h"

#include <main.h>
#include <cppmain.h>
#include "Transport.hpp"
#include "GpioPin.hpp"
#include "SX126x.hpp"
#include "SX126xConfigurator.hpp"
#include "SX126xController.hpp"
#include "CircularBuffer.hpp"

using CSPin    = GpioPin<GPIOA_BASE, SPI1_CS_Pin>;
using BusyPin  = GpioPin<GPIOA_BASE, SPI1_BUSY_Pin>;
using ResetPin = GpioPin<GPIOA_BASE, SPI1_RESET_Pin>;
using Dio1Pin  = GpioPin<GPIOA_BASE, SPI1_DIO1_Pin>;

using SpiConfig    = SPI_Stream_Config<hspi1, CSPin, 512>;
using SpiTransport = SPIStreamTransport<SpiConfig>;

using Data = std::array<uint8_t, 256>;
using Buffer = CircularBuffer<Data, 5>;
using Radio = SX126x<SpiTransport, BusyPin, ResetPin, Dio1Pin>;
using Controller = SX126xController<Radio, SX126xRadioConfig, Buffer>;


void print(const char* buffer)
{
    const size_t len = strlen(buffer);

    CDC_Transmit_FS(reinterpret_cast<uint8_t*>(const_cast<char*>(buffer)), len);
}

void cppmain()
{
	HAL_Delay(5000);
	print("start cppmain\n");

    SpiConfig config;
    SpiTransport transport(config);

    Radio radio(transport);
    print("Reset\n");
    radio.Reset();

    SX126xRadioConfig radio_config {
        .packet_type = sx126x::PacketType::LoRa,
        .frequency_hz = 917000000,
        .pa_config = sx126x::PaConfig {
        	.paDutyCycle = 0x04,
        	.hpMax = 0x07,
			.deviceSel = 0x00,
			.paLut = 0x01
    	},
        .power_dbm = 0,
        .modulation = sx126x::LoRaModulationParams {
			.sf = 7 /*SF7*/,
			.bw = 4 /*BW125kHz*/,
			.cr = 1 /*CR4/5*/,
			.ldro = 0
		},
        .packet = sx126x::LoRaPacketParams {
			.preamble_length = 8 /*preamble*/,
			.header_type = sx126x::HeaderType::Variable /*explicit header*/,
			.payload_length = 255 /*payload length*/,
			.crc = 1 /*crc on*/,
			.iq = 0
		},
		.irqs = sx126x::IrqMasks {
			.IrqMask = sx126x::IRQ::TxDone | sx126x::IRQ::RxDone | sx126x::IRQ::Timeout | sx126x::IRQ::CrcErr,
			.Dio1Mask = sx126x::IRQ::TxDone | sx126x::IRQ::RxDone | sx126x::IRQ::Timeout | sx126x::IRQ::CrcErr,
			.Dio2Mask = sx126x::IRQ::Timeout,
			.Dio3Mask = sx126x::IRQ::CrcErr

		},
        .rf_switch_enable = true,
        .tcxo_enable = true,
        .tcxo_voltage = 0x07,
        .tcxo_timeout_ticks = 320
    };

    SX126xConfigurator radio_configurator(radio, radio_config);
    radio_configurator.configure();

    Buffer rx_buffer;
    Controller controller(radio, radio_config, rx_buffer);

    while(1)
    {
		auto status = radio.GetStatus();
		auto error = radio.GetDeviceErrors();
		char buffer[256];
		snprintf(buffer, sizeof(buffer), "status %2x error %2x \n", status, error);
		print(buffer);
		HAL_Delay(1000);
    }
	print("enter loop\n");
	auto tick = HAL_GetTick();
	uint32_t uid0 = HAL_GetUIDw0();
	uint32_t uid1 = HAL_GetUIDw1();
	uint32_t uid2 = HAL_GetUIDw2();

	// Use a small random delay/jitter so the two nodes don't collide
	uint32_t tx_interval = 4000 + (uid0 % 500);
	controller.start();

	while (1)
	{
		// ------------------------------------------------------------
		// 1. CHECK FOR INCOMING PACKET (Asynchronous / Continuous)
		// ------------------------------------------------------------
		auto irq = radio.GetIrqStatus();
		if (irq != sx126x::IRQ::None)
			controller.notify_irq();

		controller.process();
		if (! rx_buffer.is_empty())
		{
			auto pkt_status = radio.GetPacketStatus();
			auto data = rx_buffer.pop();
			int len = strlen(reinterpret_cast<char*>(data.data()));
			char rx_msg[1024];
			snprintf(rx_msg, sizeof(rx_msg),
					"RX [%d bytes]: '%s' | RSSI: %d dBm | SNR: %d dB\n",
					 len, reinterpret_cast<char*>(data.data()),
					 pkt_status.rssi_dbm, pkt_status.snr_db);
			print(rx_msg);
		}

		// ------------------------------------------------------------
		// 2. PERIODIC TRANSMIT
		// ------------------------------------------------------------
		if ((HAL_GetTick() - tick) > tx_interval)
		{
			tick = HAL_GetTick();
			HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);

			// Transmit packet
			char msg[320];
			int len = snprintf(msg, sizeof(msg),
					"%0125ld: Hello from %08lX%08lX%08lX abcdefghijllmnopqrtuvwxzy ABCDEFGHIJKLMNOPQRSTUVWXYZ 01234567890 !@#$^&*()-_=+,./<>?",
					tick, uid2, uid1, uid0);
			auto ret = controller.transmit(reinterpret_cast<uint8_t*>(msg), len+1);
			if (ret)
				print("TX Done\n");
			else
				print("TX Rejected\n");
		}

//		auto state = controller.state();
//		char msg[320];
//		snprintf(msg, sizeof(msg),"radio state %d\n", static_cast<uint16_t>(state));
//		print(msg);
//
//		HAL_Delay(10);
	}
}
