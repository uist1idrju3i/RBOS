input = GPIO.new(:gpio_irq0, GPIO::IN | GPIO::PULL_DOWN)
raise "GPIO IRQ initial return" unless input.irq(trigger: GPIO::RISING, debounce_ms: 10).nil?
raise "GPIO IRQ initial event" unless input.irq_poll.nil?
NativeFixture.gpio_edge(1, 1)
NativeFixture.gpio_edge(0, 2)
NativeFixture.gpio_edge(1, 3)
NativeFixture.gpio_edge(0, 4)
NativeFixture.gpio_edge(1, 11)
edge = input.irq_poll
raise "GPIO IRQ trigger or debounce" unless edge[0] == 1 && edge[1] == 2
raise "GPIO IRQ event not consumed" unless input.irq_poll.nil?

begin
  input.setmode(GPIO::OUT)
  raise "GPIO IRQ failed to claim pin"
rescue RuntimeError => e
  raise unless e.message == "Device busy"
end

old = NativeFixture.button_generation(43)
input.irq_close
input.irq_close
raise "GPIO IRQ lost pull" unless NativeFixture.gpio_mode(43) == (GPIO::IN | GPIO::PULL_DOWN)
input.irq(trigger: GPIO::RISING | GPIO::FALLING)
NativeFixture.button_edge(43, 1, old)
raise "GPIO IRQ accepted stale edge" unless input.irq_poll.nil?
NativeFixture.gpio_edge(0, 12)
edge = input.irq_poll
raise "GPIO IRQ falling edge" unless edge[0] == 0 && edge[1] == 1
NativeFixture.event_fill
before = Button.stats[1]
NativeFixture.gpio_edge(1, 13)
raise "GPIO IRQ overflow not counted" unless Button.stats[1] == before + 1
raise "GPIO IRQ delivered dropped edge" unless input.irq_poll.nil?
input.irq_close
input.setmode(GPIO::HIGH_Z)
puts "PASS: GPIO IRQ trigger, debounce, overflow and close"

buttons = [Button.new(:sw0), Button.new(:sw1), Button.new(:sw2), Button.new(:sw3)]
input.setmode(GPIO::IN)
begin
  input.irq(trigger: GPIO::RISING)
  raise "GPIO IRQ exceeded shared watch limit"
rescue RuntimeError => e
  raise unless e.message == "Device busy"
ensure
  buttons.each { |button| button.close }
end

def await_gpio_irq(message)
  deadline = NativeFixture.adc_time + 1000
  until yield
    raise message if NativeFixture.adc_time >= deadline
    sleep_ms(1)
  end
end

$gpio_irq_worker_start = true
await_gpio_irq("GPIO IRQ worker did not start") { $gpio_irq_handle }
begin
  $gpio_irq_handle.irq_poll
  raise "GPIO IRQ allowed non-owner poll"
rescue RuntimeError => e
  raise unless e.message == "Device busy"
end
begin
  $gpio_irq_handle.irq_close
  raise "GPIO IRQ allowed non-owner close"
rescue RuntimeError => e
  raise unless e.message == "Device busy"
end
$gpio_irq_worker_finish = true
await_gpio_irq("GPIO IRQ task termination leaked watch") do
  NativeFixture.adc_service
  NativeFixture.button_generation(43) == 0
end
input.irq(trigger: GPIO::FALLING)
input.irq_close
puts "PASS: GPIO IRQ watch limits, task ownership and termination"

worker = $gpio_irq_worker
$gpio_irq_restart_input = input
$gpio_irq_worker_finish = false
$gpio_irq_handle = nil
worker.rewind
worker.run
await_gpio_irq("GPIO IRQ worker did not resubscribe") { $gpio_irq_handle }
old = NativeFixture.button_generation(43)
raise "GPIO IRQ watch missing before restart" if old == 0
$gpio_irq_handle = nil
worker.terminate
worker.rewind
worker.run
await_gpio_irq("GPIO IRQ restart retained old watch") { $gpio_irq_handle }
current = NativeFixture.button_generation(43)
raise "GPIO IRQ restart did not replace the watch" if current == 0 || current == old
$gpio_irq_worker_finish = true
puts "PASS: GPIO IRQ immediate task restart releases the old subscription"

$gpio_irq_worker_finish = false
NativeFixture.gpio_status = 1
worker.terminate
worker.rewind
$gpio_irq_handle = nil
worker.run
raise "GPIO IRQ failed stop lost the old watch" unless NativeFixture.button_generation(43) == current
begin
  input.setmode(GPIO::OUT)
  raise "GPIO IRQ failed stop released the pin"
rescue RuntimeError => e
  raise unless e.message == "Device busy"
end
NativeFixture.gpio_status = 0
await_gpio_irq("GPIO IRQ restart did not retry failed unwatch") { $gpio_irq_handle }
recovered = NativeFixture.button_generation(43)
raise "GPIO IRQ retry did not replace the watch" if recovered == 0 || recovered == current
$gpio_irq_worker_finish = true
puts "PASS: GPIO IRQ restart recovers from an unwatch failure"
