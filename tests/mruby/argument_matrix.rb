def host_argument_case(id, error, no_backend = false)
  before = [NativeFixture.gpio_calls, NativeFixture.adc_calls, NativeFixture.temperature_calls]
  total = NativeFixture.backend_calls
  caught = false
  begin
    yield
  rescue error
    caught = true
  end
  raise id unless caught
  after = [NativeFixture.gpio_calls, NativeFixture.adc_calls, NativeFixture.temperature_calls]
  raise id + " hardware side effect" unless before == after
  raise id + " backend reached" if no_backend && total != NativeFixture.backend_calls
end

gpio = GPIO.new(:led1, GPIO::OUT)
button = Button.new(:sw0)
adc = ADC.internal(:vdd)
request = adc.__start(false)
pwm = PWM.new(:led3)
def check_uart_arguments
  uart = UART.new(30)

  host_argument_case("native-arg-250", ArgumentError, true) { UART.new(30, 30) }
  host_argument_case("native-arg-251", TypeError, true) { UART.new([]) }
  host_argument_case("native-arg-252", RangeError, true) { UART.new(29) }
  host_argument_case("native-arg-253", RangeError, true) { UART.new(31) }
  host_argument_case("native-arg-254", ArgumentError, true) { UART.new(30, unknown: true) }
  host_argument_case("native-arg-255", ArgumentError, true) { uart.read() }
  host_argument_case("native-arg-256", ArgumentError, true) { uart.read(1, 2) }
  host_argument_case("native-arg-257", TypeError, true) { uart.read(nil) }
  host_argument_case("native-arg-258", TypeError, true) { uart.read('1') }
  host_argument_case("native-arg-259", RangeError, true) { uart.read(-1) }
  host_argument_case("native-arg-260", RangeError, true) { uart.read(257) }
  host_argument_case("native-arg-261", ArgumentError, true) { uart.read(1, unknown: true) }
  host_argument_case("native-arg-262", ArgumentError, true) { uart.read_nonblock() }
  host_argument_case("native-arg-263", ArgumentError, true) { uart.read_nonblock(1, 2) }
  host_argument_case("native-arg-264", TypeError, true) { uart.read_nonblock(nil) }
  host_argument_case("native-arg-265", TypeError, true) { uart.read_nonblock('1') }
  host_argument_case("native-arg-266", RangeError, true) { uart.read_nonblock(-1) }
  host_argument_case("native-arg-267", RangeError, true) { uart.read_nonblock(257) }
  host_argument_case("native-arg-268", ArgumentError, true) { uart.read_nonblock(1, unknown: true) }
  host_argument_case("native-arg-269", ArgumentError, true) { uart.bytes_available(1) }
  host_argument_case("native-arg-270", ArgumentError, true) { uart.bytes_available(nil) }
  host_argument_case("native-arg-271", ArgumentError, true) { uart.bytes_available([]) }
  host_argument_case("native-arg-272", ArgumentError, true) { uart.bytes_available(unknown: true) }
  host_argument_case("native-arg-273", ArgumentError, true) { uart.write() }
  host_argument_case("native-arg-274", ArgumentError, true) { uart.write('', '') }
  host_argument_case("native-arg-275", TypeError, true) { uart.write(nil) }
  host_argument_case("native-arg-276", TypeError, true) { uart.write(1) }
  host_argument_case("native-arg-277", ArgumentError, true) { uart.write('', unknown: true) }
  host_argument_case("native-arg-278", ArgumentError, true) { uart.flush(1) }
  host_argument_case("native-arg-279", ArgumentError, true) { uart.flush(nil) }
  host_argument_case("native-arg-280", ArgumentError, true) { uart.flush([]) }
  host_argument_case("native-arg-281", ArgumentError, true) { uart.flush(unknown: true) }
  host_argument_case("native-arg-282", ArgumentError, true) { uart.close(1) }
  host_argument_case("native-arg-283", ArgumentError, true) { uart.close(nil) }
  host_argument_case("native-arg-284", ArgumentError, true) { uart.close([]) }
  host_argument_case("native-arg-285", ArgumentError, true) { uart.close(unknown: true) }
  host_argument_case("native-arg-286", ArgumentError, true) { uart.__tx_status(1) }
  host_argument_case("native-arg-287", ArgumentError, true) { uart.__tx_status(nil) }
  host_argument_case("native-arg-288", ArgumentError, true) { uart.__tx_status([]) }
  host_argument_case("native-arg-289", ArgumentError, true) { uart.__tx_status(unknown: true) }
  host_argument_case("native-arg-290", ArgumentError, true) { uart.__tx_timeout(1) }
  host_argument_case("native-arg-291", ArgumentError, true) { uart.__tx_timeout(nil) }
  host_argument_case("native-arg-292", ArgumentError, true) { uart.__tx_timeout([]) }
  host_argument_case("native-arg-293", ArgumentError, true) { uart.__tx_timeout(unknown: true) }
  host_argument_case("native-arg-294", ArgumentError, true) { uart.__clock_ms(1) }
  host_argument_case("native-arg-295", ArgumentError, true) { uart.__clock_ms(nil) }
  host_argument_case("native-arg-296", ArgumentError, true) { uart.__clock_ms([]) }
  host_argument_case("native-arg-297", ArgumentError, true) { uart.__clock_ms(unknown: true) }
  host_argument_case("native-arg-298", ArgumentError, true) { uart.__timeout_ms(1) }
  host_argument_case("native-arg-299", ArgumentError, true) { uart.__timeout_ms(nil) }
  host_argument_case("native-arg-300", ArgumentError, true) { uart.__timeout_ms([]) }
  host_argument_case("native-arg-301", ArgumentError, true) { uart.__timeout_ms(unknown: true) }
  uart.close
end

check_uart_arguments

def check_storage_arguments
  host_argument_case("native-arg-327", TypeError, true) { Storage.new() }

  host_argument_case("native-arg-302", ArgumentError, true) { Storage.[]() }
  host_argument_case("native-arg-303", ArgumentError, true) { Storage.[](0, 1) }
  host_argument_case("native-arg-304", TypeError, true) { Storage.[](nil) }
  host_argument_case("native-arg-305", TypeError, true) { Storage.[]('0') }
  host_argument_case("native-arg-306", RangeError, true) { Storage.[](-1) }
  host_argument_case("native-arg-307", RangeError, true) { Storage.[](8) }
  host_argument_case("native-arg-308", ArgumentError, true) { Storage.[](0, bad: true) }
  host_argument_case("native-arg-309", ArgumentError, true) { Storage.[]=(0) }
  host_argument_case("native-arg-310", ArgumentError, true) { Storage.[]=(0, '', 1) }
  host_argument_case("native-arg-311", TypeError, true) { Storage.[]=(0, nil) }
  host_argument_case("native-arg-312", TypeError, true) { Storage.[]=(0, 1) }
  host_argument_case("native-arg-313", RangeError, true) { Storage.[]=(-1, '') }
  host_argument_case("native-arg-314", RangeError, true) { Storage.[]=(0, 'a' * 25) }
  storage_arguments = [0, '']
  host_argument_case("native-arg-315", ArgumentError, true) { Storage.[]=(*storage_arguments, bad: true) }
  host_argument_case("native-arg-316", ArgumentError, true) { Storage.delete() }
  host_argument_case("native-arg-317", ArgumentError, true) { Storage.delete(0, 1) }
  host_argument_case("native-arg-318", TypeError, true) { Storage.delete(nil) }
  host_argument_case("native-arg-319", TypeError, true) { Storage.delete('0') }
  host_argument_case("native-arg-320", RangeError, true) { Storage.delete(-1) }
  host_argument_case("native-arg-321", RangeError, true) { Storage.delete(8) }
  host_argument_case("native-arg-322", ArgumentError, true) { Storage.delete(0, bad: true) }
  host_argument_case("native-arg-323", ArgumentError, true) { Storage.ready?(0) }
  host_argument_case("native-arg-324", ArgumentError, true) { Storage.ready?(nil) }
  host_argument_case("native-arg-325", ArgumentError, true) { Storage.ready?([]) }
  host_argument_case("native-arg-326", ArgumentError, true) { Storage.ready?(bad: true) }
end

check_storage_arguments
def check_rng_arguments
  host_argument_case("native-arg-328", ArgumentError, true) { RNG.bytes() }
  host_argument_case("native-arg-329", ArgumentError, true) { RNG.bytes(1, 2) }
  host_argument_case("native-arg-330", TypeError, true) { RNG.bytes(nil) }
  host_argument_case("native-arg-331", TypeError, true) { RNG.bytes("1") }
  host_argument_case("native-arg-332", RangeError, true) { RNG.bytes(-1) }
  host_argument_case("native-arg-333", RangeError, true) { RNG.bytes(257) }
  host_argument_case("native-arg-334", ArgumentError, true) { RNG.bytes(1, unexpected: nil) }
  host_argument_case("native-arg-335", TypeError, true) { RNG.new() }
end
check_rng_arguments

def check_clock_arguments
  host_argument_case("native-arg-336", ArgumentError, true) { Clock.monotonic_ms(0) }
  host_argument_case("native-arg-337", ArgumentError, true) { Clock.monotonic_ms(nil) }
  host_argument_case("native-arg-338", ArgumentError, true) { Clock.monotonic_ms([]) }
  host_argument_case("native-arg-339", ArgumentError, true) { Clock.monotonic_ms(unexpected: nil) }
  host_argument_case("native-arg-340", ArgumentError, true) { Clock.monotonic_us(0) }
  host_argument_case("native-arg-341", ArgumentError, true) { Clock.monotonic_us(nil) }
  host_argument_case("native-arg-342", ArgumentError, true) { Clock.monotonic_us([]) }
  host_argument_case("native-arg-343", ArgumentError, true) { Clock.monotonic_us(unexpected: nil) }
  host_argument_case("native-arg-344", TypeError, true) { Clock.new() }
end
check_clock_arguments

def check_power_arguments
  host_argument_case("native-arg-345", ArgumentError, true) { Power.system_off() }
  host_argument_case("native-arg-346", ArgumentError, true) { Power.system_off(0, wake: :button1) }
  host_argument_case("native-arg-347", TypeError, true) { Power.system_off(wake: nil) }
  host_argument_case("native-arg-348", TypeError, true) { Power.system_off(wake: "button1") }
  host_argument_case("native-arg-349", ArgumentError, true) { Power.system_off(wake: :button1, extra: nil) }
  host_argument_case("native-arg-350", ArgumentError, true) { Power.system_off(wake: :button0) }
  host_argument_case("native-arg-351", TypeError, true) { Power.new() }
end
check_power_arguments

def check_optional_peripheral_arguments
  input = GPIO.new(:gpio_irq0, GPIO::IN)
  host_argument_case("native-arg-352", ArgumentError, true) { input.irq() }
  host_argument_case("native-arg-353", ArgumentError, true) { input.irq(0, trigger: GPIO::RISING) }
  host_argument_case("native-arg-354", TypeError, true) { input.irq(trigger: nil) }
  host_argument_case("native-arg-355", TypeError, true) { input.irq(trigger: "rising") }
  host_argument_case("native-arg-356", RangeError, true) { input.irq(trigger: 0) }
  host_argument_case("native-arg-357", RangeError, true) { input.irq(trigger: 4) }
  host_argument_case("native-arg-358", ArgumentError, true) { input.irq(trigger: GPIO::RISING, extra: true) }
  host_argument_case("native-arg-359", RangeError, true) { input.irq(trigger: GPIO::RISING, debounce_ms: -1) }
  host_argument_case("native-arg-360", ArgumentError, true) { input.irq_poll(nil) }
  host_argument_case("native-arg-361", ArgumentError, true) { input.irq_poll("edge") }
  host_argument_case("native-arg-362", ArgumentError, true) { input.irq_poll(extra: true) }
  host_argument_case("native-arg-363", ArgumentError, true) { input.irq_close(nil) }
  host_argument_case("native-arg-364", ArgumentError, true) { input.irq_close("edge") }
  host_argument_case("native-arg-365", ArgumentError, true) { input.irq_close(extra: true) }

  host_argument_case("native-arg-366", ArgumentError, true) { NFC.start() }
  host_argument_case("native-arg-367", ArgumentError, true) { NFC.start("https://example.com") }
  host_argument_case("native-arg-368", TypeError, true) { NFC.start(uri: nil) }
  host_argument_case("native-arg-369", TypeError, true) { NFC.start(text: [], lang: "en") }
  host_argument_case("native-arg-370", ArgumentError, true) { NFC.start(uri: "") }
  host_argument_case("native-arg-371", RangeError, true) { NFC.start(uri: "x:" + "a" * 979) }
  host_argument_case("native-arg-372", ArgumentError, true) { NFC.start(uri: "https://a", extra: true) }
  host_argument_case("native-arg-373", ArgumentError, true) { NFC.stop(nil) }
  host_argument_case("native-arg-374", ArgumentError, true) { NFC.stop("tag") }
  host_argument_case("native-arg-375", ArgumentError, true) { NFC.stop(extra: nil) }
  host_argument_case("native-arg-376", TypeError, true) { NFC.new() }
  host_argument_case("ble-arg-1", ArgumentError, true) { BLE.advertise() }
  host_argument_case("ble-arg-2", ArgumentError, true) { BLE.advertise("rbos") }
  host_argument_case("ble-arg-3", TypeError, true) { BLE.advertise(name: nil) }
  host_argument_case("ble-arg-4", TypeError, true) { BLE.advertise(name: []) }
  host_argument_case("ble-arg-5", RangeError, true) { BLE.advertise(name: "") }
  host_argument_case("ble-arg-6", RangeError, true) { BLE.advertise(name: "a" * 27) }
  host_argument_case("ble-arg-7", ArgumentError, true) { BLE.advertise(name: "RBOS", extra: nil) }
  host_argument_case("ble-arg-10", TypeError, true) { BLE.value=(nil) }
  host_argument_case("ble-arg-11", TypeError, true) { BLE.value=([]) }
  host_argument_case("ble-arg-12", RangeError, true) { BLE.value=("x" * 21) }
  host_argument_case("ble-arg-14", ArgumentError, true) { BLE.notify(nil) }
  host_argument_case("ble-arg-15", ArgumentError, true) { BLE.notify([]) }
  host_argument_case("ble-arg-16", ArgumentError, true) { BLE.notify(extra: nil) }
  host_argument_case("ble-arg-17", ArgumentError, true) { BLE.connected?(nil) }
  host_argument_case("ble-arg-18", ArgumentError, true) { BLE.connected?([]) }
  host_argument_case("ble-arg-19", ArgumentError, true) { BLE.connected?(extra: nil) }
  host_argument_case("ble-arg-20", ArgumentError, true) { BLE.subscribed?(nil) }
  host_argument_case("ble-arg-21", ArgumentError, true) { BLE.subscribed?([]) }
  host_argument_case("ble-arg-22", ArgumentError, true) { BLE.subscribed?(extra: nil) }
  host_argument_case("ble-arg-23", ArgumentError, true) { BLE.close(nil) }
  host_argument_case("ble-arg-24", ArgumentError, true) { BLE.close([]) }
  host_argument_case("ble-arg-25", ArgumentError, true) { BLE.close(extra: nil) }
  host_argument_case("ble-arg-26", TypeError, true) { BLE.new() }
end
check_optional_peripheral_arguments

host_argument_case("native-arg-206", ArgumentError, false) { PWM.new() }
host_argument_case("native-arg-207", ArgumentError, false) { PWM.new(46, 0) }
host_argument_case("native-arg-208", TypeError, false) { PWM.new(nil) }
host_argument_case("native-arg-209", TypeError, false) { PWM.new([]) }
host_argument_case("native-arg-210", RangeError, false) { PWM.new(-1) }
host_argument_case("native-arg-211", RangeError, false) { PWM.new(2147483647) }
host_argument_case("native-arg-212", ArgumentError, true) { PWM.new(46, unexpected: nil) }
host_argument_case("native-arg-213", ArgumentError, true) { PWM.new(46, unexpected: nil) }
host_argument_case("native-arg-214", ArgumentError, false) { pwm.frequency() }
host_argument_case("native-arg-215", ArgumentError, false) { pwm.frequency(0, 0) }
host_argument_case("native-arg-216", TypeError, false) { pwm.frequency(nil) }
host_argument_case("native-arg-217", TypeError, false) { pwm.frequency([]) }
host_argument_case("native-arg-218", RangeError, false) { pwm.frequency(-1) }
host_argument_case("native-arg-219", RangeError, false) { pwm.frequency(500001) }
host_argument_case("native-arg-220", ArgumentError, true) { pwm.frequency(0, unexpected: nil) }
host_argument_case("native-arg-221", ArgumentError, true) { pwm.frequency(0, unexpected: nil) }
host_argument_case("native-arg-222", ArgumentError, false) { pwm.period_us() }
host_argument_case("native-arg-223", ArgumentError, false) { pwm.period_us(0, 0) }
host_argument_case("native-arg-224", TypeError, false) { pwm.period_us(nil) }
host_argument_case("native-arg-225", TypeError, false) { pwm.period_us([]) }
host_argument_case("native-arg-226", RangeError, false) { pwm.period_us(1) }
host_argument_case("native-arg-227", RangeError, false) { pwm.period_us(32768) }
host_argument_case("native-arg-228", ArgumentError, true) { pwm.period_us(0, unexpected: nil) }
host_argument_case("native-arg-229", ArgumentError, true) { pwm.period_us(0, unexpected: nil) }
host_argument_case("native-arg-230", ArgumentError, false) { pwm.duty() }
host_argument_case("native-arg-231", ArgumentError, false) { pwm.duty(0, 0) }
host_argument_case("native-arg-232", TypeError, false) { pwm.duty(nil) }
host_argument_case("native-arg-233", TypeError, false) { pwm.duty([]) }
host_argument_case("native-arg-234", RangeError, false) { pwm.duty(-1) }
host_argument_case("native-arg-235", RangeError, false) { pwm.duty(101) }
host_argument_case("native-arg-236", ArgumentError, true) { pwm.duty(0, unexpected: nil) }
host_argument_case("native-arg-237", ArgumentError, true) { pwm.duty(0, unexpected: nil) }
host_argument_case("native-arg-238", ArgumentError, false) { pwm.pulse_width_us() }
host_argument_case("native-arg-239", ArgumentError, false) { pwm.pulse_width_us(0, 0) }
host_argument_case("native-arg-240", TypeError, false) { pwm.pulse_width_us(nil) }
host_argument_case("native-arg-241", TypeError, false) { pwm.pulse_width_us([]) }
host_argument_case("native-arg-242", RangeError, false) { pwm.pulse_width_us(-1) }
host_argument_case("native-arg-243", ArgumentError, true) { pwm.pulse_width_us(0, unexpected: nil) }
host_argument_case("native-arg-244", ArgumentError, true) { pwm.pulse_width_us(0, unexpected: nil) }
host_argument_case("native-arg-245", ArgumentError, false) { pwm.close(0) }
host_argument_case("native-arg-246", ArgumentError, false) { pwm.close(nil) }
host_argument_case("native-arg-247", ArgumentError, false) { pwm.close([]) }
host_argument_case("native-arg-248", ArgumentError, true) { pwm.close(unexpected: nil) }
host_argument_case("native-arg-249", ArgumentError, true) { pwm.close(unexpected: nil) }
pwm.close

host_argument_case("native-arg-1", ArgumentError, false) { Temperature.read(0) }
host_argument_case("native-arg-2", ArgumentError, false) { Temperature.read(nil) }
host_argument_case("native-arg-3", ArgumentError, false) { Temperature.read([]) }
host_argument_case("native-arg-4", ArgumentError, false) { Temperature.read(unexpected: nil) }
host_argument_case("native-arg-5", ArgumentError, true) { Temperature.read(unexpected: nil) }

host_argument_case("native-arg-6", TypeError, false) { Temperature.new(0) }
host_argument_case("native-arg-7", TypeError, false) { Temperature.new(nil) }
host_argument_case("native-arg-8", TypeError, false) { Temperature.new([]) }
host_argument_case("native-arg-9", TypeError, false) { Temperature.new(unexpected: nil) }
host_argument_case("native-arg-10", TypeError, true) { Temperature.new(unexpected: nil) }

host_argument_case("native-arg-11", ArgumentError, false) { ADC.internal() }
host_argument_case("native-arg-12", ArgumentError, false) { ADC.internal(:vdd, 0) }
host_argument_case("native-arg-13", TypeError, false) { ADC.internal(nil) }
host_argument_case("native-arg-14", TypeError, false) { ADC.internal([]) }
host_argument_case("native-arg-15", ArgumentError, false) { ADC.internal(:vdd, unexpected: nil) }
host_argument_case("native-arg-16", ArgumentError, true) { ADC.internal(:vdd, unexpected: nil) }

host_argument_case("native-arg-17", ArgumentError, true) { ADC.new() }
host_argument_case("native-arg-18", TypeError, true) { ADC.new(nil) }
host_argument_case("native-arg-19", TypeError, true) { ADC.new([]) }
host_argument_case("native-arg-20", ArgumentError, true) { ADC.new(:adc_ext0, unexpected: nil) }
host_argument_case("native-arg-21", ArgumentError, true) { ADC.new(44, unexpected: nil) }

host_argument_case("native-arg-22", ArgumentError, false) { adc.read_raw(0) }
host_argument_case("native-arg-23", ArgumentError, false) { adc.read_raw(nil) }
host_argument_case("native-arg-24", ArgumentError, false) { adc.read_raw([]) }
host_argument_case("native-arg-25", ArgumentError, false) { adc.read_raw(unexpected: nil) }
host_argument_case("native-arg-26", ArgumentError, true) { adc.read_raw(unexpected: nil) }

host_argument_case("native-arg-27", ArgumentError, false) { adc.read_voltage(0) }
host_argument_case("native-arg-28", ArgumentError, false) { adc.read_voltage(nil) }
host_argument_case("native-arg-29", ArgumentError, false) { adc.read_voltage([]) }
host_argument_case("native-arg-30", ArgumentError, false) { adc.read_voltage(unexpected: nil) }
host_argument_case("native-arg-31", ArgumentError, true) { adc.read_voltage(unexpected: nil) }

host_argument_case("native-arg-32", ArgumentError, false) { adc.read(0) }
host_argument_case("native-arg-33", ArgumentError, false) { adc.read(nil) }
host_argument_case("native-arg-34", ArgumentError, false) { adc.read([]) }
host_argument_case("native-arg-35", ArgumentError, false) { adc.read(unexpected: nil) }
host_argument_case("native-arg-36", ArgumentError, true) { adc.read(unexpected: nil) }

host_argument_case("native-arg-37", ArgumentError, false) { adc.__start() }
host_argument_case("native-arg-38", ArgumentError, false) { adc.__start(false, 0) }
host_argument_case("native-arg-39", TypeError, false) { adc.__start(nil) }
host_argument_case("native-arg-40", TypeError, false) { adc.__start([]) }
host_argument_case("native-arg-41", ArgumentError, false) { adc.__start(false, unexpected: nil) }
host_argument_case("native-arg-42", ArgumentError, true) { adc.__start(false, unexpected: nil) }

host_argument_case("native-arg-43", ArgumentError, false) { adc.__poll() }
host_argument_case("native-arg-44", ArgumentError, false) { adc.__poll(request, 0) }
host_argument_case("native-arg-45", TypeError, false) { adc.__poll(nil) }
host_argument_case("native-arg-46", TypeError, false) { adc.__poll([]) }
host_argument_case("native-arg-47", ArgumentError, false) { adc.__poll(request, unexpected: nil) }
host_argument_case("native-arg-48", ArgumentError, true) { adc.__poll(request, unexpected: nil) }

host_argument_case("native-arg-49", ArgumentError, false) { adc.__finish() }
host_argument_case("native-arg-50", ArgumentError, false) { adc.__finish(request, 0) }
host_argument_case("native-arg-51", TypeError, false) { adc.__finish(nil) }
host_argument_case("native-arg-52", TypeError, false) { adc.__finish([]) }
host_argument_case("native-arg-53", ArgumentError, false) { adc.__finish(request, unexpected: nil) }
host_argument_case("native-arg-54", ArgumentError, true) { adc.__finish(request, unexpected: nil) }

host_argument_case("native-arg-55", ArgumentError, false) { adc.__measure() }
host_argument_case("native-arg-56", ArgumentError, false) { adc.__measure(false, 0) }
host_argument_case("native-arg-57", TypeError, false) { adc.__measure(nil) }
host_argument_case("native-arg-58", TypeError, false) { adc.__measure([]) }
host_argument_case("native-arg-59", ArgumentError, false) { adc.__measure(false, unexpected: nil) }
host_argument_case("native-arg-60", ArgumentError, true) { adc.__measure(false, unexpected: nil) }

host_argument_case("native-arg-61", TypeError, false) { RBOSADCRequest.new(0) }
host_argument_case("native-arg-62", TypeError, false) { RBOSADCRequest.new(nil) }
host_argument_case("native-arg-63", TypeError, false) { RBOSADCRequest.new([]) }
host_argument_case("native-arg-64", TypeError, false) { RBOSADCRequest.new(unexpected: nil) }
host_argument_case("native-arg-65", TypeError, true) { RBOSADCRequest.new(unexpected: nil) }

host_argument_case("native-arg-66", TypeError, false) { RBOSButtonSubscription.new(0) }
host_argument_case("native-arg-67", TypeError, false) { RBOSButtonSubscription.new(nil) }
host_argument_case("native-arg-68", TypeError, false) { RBOSButtonSubscription.new([]) }
host_argument_case("native-arg-69", TypeError, false) { RBOSButtonSubscription.new(unexpected: nil) }
host_argument_case("native-arg-70", TypeError, true) { RBOSButtonSubscription.new(unexpected: nil) }

host_argument_case("native-arg-71", ArgumentError, false) { Button.new() }
host_argument_case("native-arg-72", ArgumentError, false) { Button.new(:sw1, 0) }
host_argument_case("native-arg-73", TypeError, false) { Button.new(nil) }
host_argument_case("native-arg-74", TypeError, false) { Button.new([]) }
host_argument_case("native-arg-75", RangeError, false) { Button.new(-1) }
host_argument_case("native-arg-76", RangeError, false) { Button.new(2147483647) }
host_argument_case("native-arg-77", ArgumentError, false) { Button.new(:sw1, unexpected: nil) }
host_argument_case("native-arg-78", ArgumentError, true) { Button.new(:sw1, unexpected: nil) }

host_argument_case("native-arg-79", ArgumentError, false) { Button.stats(0) }
host_argument_case("native-arg-80", ArgumentError, false) { Button.stats(nil) }
host_argument_case("native-arg-81", ArgumentError, false) { Button.stats([]) }
host_argument_case("native-arg-82", ArgumentError, false) { Button.stats(unexpected: nil) }
host_argument_case("native-arg-83", ArgumentError, true) { Button.stats(unexpected: nil) }

host_argument_case("native-arg-84", ArgumentError, false) { button.poll(0) }
host_argument_case("native-arg-85", ArgumentError, false) { button.poll(nil) }
host_argument_case("native-arg-86", ArgumentError, false) { button.poll([]) }
host_argument_case("native-arg-87", ArgumentError, false) { button.poll(unexpected: nil) }
host_argument_case("native-arg-88", ArgumentError, true) { button.poll(unexpected: nil) }

host_argument_case("native-arg-89", ArgumentError, false) { button.wait(0) }
host_argument_case("native-arg-90", ArgumentError, false) { button.wait(nil) }
host_argument_case("native-arg-91", ArgumentError, false) { button.wait([]) }
host_argument_case("native-arg-92", ArgumentError, false) { button.wait(unexpected: nil) }
host_argument_case("native-arg-93", ArgumentError, true) { button.wait(unexpected: nil) }

host_argument_case("native-arg-94", ArgumentError, false) { button.each_event(0) }
host_argument_case("native-arg-95", ArgumentError, false) { button.each_event(nil) }
host_argument_case("native-arg-96", ArgumentError, false) { button.each_event([]) }
host_argument_case("native-arg-97", ArgumentError, false) { button.each_event(unexpected: nil) }
host_argument_case("native-arg-98", ArgumentError, true) { button.each_event(unexpected: nil) }

host_argument_case("native-arg-99", ArgumentError, false) { button.pressed?(0) }
host_argument_case("native-arg-100", ArgumentError, false) { button.pressed?(nil) }
host_argument_case("native-arg-101", ArgumentError, false) { button.pressed?([]) }
host_argument_case("native-arg-102", ArgumentError, false) { button.pressed?(unexpected: nil) }
host_argument_case("native-arg-103", ArgumentError, true) { button.pressed?(unexpected: nil) }

host_argument_case("native-arg-104", ArgumentError, false) { button.close(0) }
host_argument_case("native-arg-105", ArgumentError, false) { button.close(nil) }
host_argument_case("native-arg-106", ArgumentError, false) { button.close([]) }
host_argument_case("native-arg-107", ArgumentError, false) { button.close(unexpected: nil) }
host_argument_case("native-arg-108", ArgumentError, true) { button.close(unexpected: nil) }

host_argument_case("native-arg-109", ArgumentError, false) { GPIO.new() }
host_argument_case("native-arg-110", ArgumentError, false) { GPIO.new(:led2, GPIO::OUT, 0) }
host_argument_case("native-arg-111", TypeError, false) { GPIO.new(:led2, nil) }
host_argument_case("native-arg-112", TypeError, false) { GPIO.new(:led2, []) }
host_argument_case("native-arg-113", RangeError, false) { GPIO.new(:led2, -1) }
host_argument_case("native-arg-114", ArgumentError, false) { GPIO.new(:led2, 2147483647) }
host_argument_case("native-arg-115", ArgumentError, false) { GPIO.new(:led2, GPIO::OUT, unexpected: nil) }
host_argument_case("native-arg-116", ArgumentError, true) { GPIO.new(:led2, GPIO::OUT, unexpected: nil) }

host_argument_case("native-arg-117", ArgumentError, false) { GPIO.setmode() }
host_argument_case("native-arg-118", ArgumentError, false) { GPIO.setmode(:led2, GPIO::OUT, 0) }
host_argument_case("native-arg-119", TypeError, false) { GPIO.setmode(:led2, nil) }
host_argument_case("native-arg-120", TypeError, false) { GPIO.setmode(:led2, []) }
host_argument_case("native-arg-121", RangeError, false) { GPIO.setmode(:led2, -1) }
host_argument_case("native-arg-122", ArgumentError, false) { GPIO.setmode(:led2, 2147483647) }
host_argument_case("native-arg-123", ArgumentError, false) { GPIO.setmode(:led2, GPIO::OUT, unexpected: nil) }
host_argument_case("native-arg-124", ArgumentError, true) { GPIO.setmode(:led2, GPIO::OUT, unexpected: nil) }

host_argument_case("native-arg-125", ArgumentError, false) { GPIO.read_at() }
host_argument_case("native-arg-126", ArgumentError, false) { GPIO.read_at(:led1, 0) }
host_argument_case("native-arg-127", TypeError, false) { GPIO.read_at(nil) }
host_argument_case("native-arg-128", TypeError, false) { GPIO.read_at([]) }
host_argument_case("native-arg-129", RangeError, false) { GPIO.read_at(-1) }
host_argument_case("native-arg-130", RangeError, false) { GPIO.read_at(2147483647) }
host_argument_case("native-arg-131", ArgumentError, false) { GPIO.read_at(:led1, unexpected: nil) }
host_argument_case("native-arg-132", ArgumentError, true) { GPIO.read_at(:led1, unexpected: nil) }

host_argument_case("native-arg-133", ArgumentError, false) { GPIO.high_at?() }
host_argument_case("native-arg-134", ArgumentError, false) { GPIO.high_at?(:led1, 0) }
host_argument_case("native-arg-135", TypeError, false) { GPIO.high_at?(nil) }
host_argument_case("native-arg-136", TypeError, false) { GPIO.high_at?([]) }
host_argument_case("native-arg-137", RangeError, false) { GPIO.high_at?(-1) }
host_argument_case("native-arg-138", RangeError, false) { GPIO.high_at?(2147483647) }
host_argument_case("native-arg-139", ArgumentError, false) { GPIO.high_at?(:led1, unexpected: nil) }
host_argument_case("native-arg-140", ArgumentError, true) { GPIO.high_at?(:led1, unexpected: nil) }

host_argument_case("native-arg-141", ArgumentError, false) { GPIO.low_at?() }
host_argument_case("native-arg-142", ArgumentError, false) { GPIO.low_at?(:led1, 0) }
host_argument_case("native-arg-143", TypeError, false) { GPIO.low_at?(nil) }
host_argument_case("native-arg-144", TypeError, false) { GPIO.low_at?([]) }
host_argument_case("native-arg-145", RangeError, false) { GPIO.low_at?(-1) }
host_argument_case("native-arg-146", RangeError, false) { GPIO.low_at?(2147483647) }
host_argument_case("native-arg-147", ArgumentError, false) { GPIO.low_at?(:led1, unexpected: nil) }
host_argument_case("native-arg-148", ArgumentError, true) { GPIO.low_at?(:led1, unexpected: nil) }

host_argument_case("native-arg-149", ArgumentError, false) { GPIO.write_at() }
host_argument_case("native-arg-150", ArgumentError, false) { GPIO.write_at(:led1, 0, 0) }
host_argument_case("native-arg-151", TypeError, false) { GPIO.write_at(:led1, nil) }
host_argument_case("native-arg-152", TypeError, false) { GPIO.write_at(:led1, []) }
host_argument_case("native-arg-153", RangeError, false) { GPIO.write_at(:led1, -1) }
host_argument_case("native-arg-154", RangeError, false) { GPIO.write_at(:led1, 2) }
host_argument_case("native-arg-155", ArgumentError, false) { GPIO.write_at(:led1, 0, unexpected: nil) }
host_argument_case("native-arg-156", ArgumentError, true) { GPIO.write_at(:led1, 0, unexpected: nil) }

host_argument_case("native-arg-157", ArgumentError, false) { gpio.read(0) }
host_argument_case("native-arg-158", ArgumentError, false) { gpio.read(nil) }
host_argument_case("native-arg-159", ArgumentError, false) { gpio.read([]) }
host_argument_case("native-arg-160", ArgumentError, false) { gpio.read(unexpected: nil) }
host_argument_case("native-arg-161", ArgumentError, true) { gpio.read(unexpected: nil) }

host_argument_case("native-arg-162", ArgumentError, false) { gpio.high?(0) }
host_argument_case("native-arg-163", ArgumentError, false) { gpio.high?(nil) }
host_argument_case("native-arg-164", ArgumentError, false) { gpio.high?([]) }
host_argument_case("native-arg-165", ArgumentError, false) { gpio.high?(unexpected: nil) }
host_argument_case("native-arg-166", ArgumentError, true) { gpio.high?(unexpected: nil) }

host_argument_case("native-arg-167", ArgumentError, false) { gpio.low?(0) }
host_argument_case("native-arg-168", ArgumentError, false) { gpio.low?(nil) }
host_argument_case("native-arg-169", ArgumentError, false) { gpio.low?([]) }
host_argument_case("native-arg-170", ArgumentError, false) { gpio.low?(unexpected: nil) }
host_argument_case("native-arg-171", ArgumentError, true) { gpio.low?(unexpected: nil) }

host_argument_case("native-arg-172", ArgumentError, false) { gpio.write() }
host_argument_case("native-arg-173", ArgumentError, false) { gpio.write(0, 0) }
host_argument_case("native-arg-174", TypeError, false) { gpio.write(nil) }
host_argument_case("native-arg-175", TypeError, false) { gpio.write([]) }
host_argument_case("native-arg-176", RangeError, false) { gpio.write(-1) }
host_argument_case("native-arg-177", RangeError, false) { gpio.write(2) }
host_argument_case("native-arg-178", ArgumentError, false) { gpio.write(0, unexpected: nil) }
host_argument_case("native-arg-179", ArgumentError, true) { gpio.write(0, unexpected: nil) }

host_argument_case("native-arg-180", ArgumentError, false) { gpio.setmode() }
host_argument_case("native-arg-181", ArgumentError, false) { gpio.setmode(GPIO::OUT, 0) }
host_argument_case("native-arg-182", TypeError, false) { gpio.setmode(nil) }
host_argument_case("native-arg-183", TypeError, false) { gpio.setmode([]) }
host_argument_case("native-arg-184", RangeError, false) { gpio.setmode(-1) }
host_argument_case("native-arg-185", ArgumentError, false) { gpio.setmode(2147483647) }
host_argument_case("native-arg-186", ArgumentError, false) { gpio.setmode(GPIO::OUT, unexpected: nil) }
host_argument_case("native-arg-187", ArgumentError, true) { gpio.setmode(GPIO::OUT, unexpected: nil) }

host_argument_case("native-arg-188", TypeError, false) { GPIO.new(nil, GPIO::OUT) }
host_argument_case("native-arg-189", TypeError, false) { GPIO.new([], GPIO::OUT) }
host_argument_case("native-arg-190", RangeError, false) { GPIO.new(-1, GPIO::OUT) }
host_argument_case("native-arg-191", RangeError, false) { GPIO.new(2147483647, GPIO::OUT) }
host_argument_case("native-arg-192", ArgumentError, false) { GPIO.new(:led1) }
host_argument_case("native-arg-193", TypeError, false) { GPIO.setmode(nil, GPIO::OUT) }
host_argument_case("native-arg-194", TypeError, false) { GPIO.setmode([], GPIO::OUT) }
host_argument_case("native-arg-195", RangeError, false) { GPIO.setmode(-1, GPIO::OUT) }
host_argument_case("native-arg-196", RangeError, false) { GPIO.setmode(2147483647, GPIO::OUT) }
host_argument_case("native-arg-197", ArgumentError, false) { GPIO.setmode(:led1) }
host_argument_case("native-arg-198", TypeError, false) { GPIO.write_at(nil, 0) }
host_argument_case("native-arg-199", TypeError, false) { GPIO.write_at([], 0) }
host_argument_case("native-arg-200", RangeError, false) { GPIO.write_at(-1, 0) }
host_argument_case("native-arg-201", RangeError, false) { GPIO.write_at(2147483647, 0) }
host_argument_case("native-arg-202", ArgumentError, false) { GPIO.write_at(:led1) }
host_argument_case("native-arg-203", ArgumentError, true) { ADC.new(44, 0) }
host_argument_case("native-arg-204", RangeError, true) { ADC.new(-1) }
host_argument_case("native-arg-205", RangeError, false) { ADC.new(2147483647) }
adc.__finish(request)
NativeFixture.adc_service
button.close
puts 'PASS: native argument matrix'
