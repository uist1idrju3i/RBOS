def pwm_error(klass, message = nil)
  raised = false
  begin
    yield
  rescue klass => error
    raise if message && error.message != message
    raised = true
  end
  raise 'unexpected PWM result' unless raised
end

before = NativeFixture.backend_calls
pwm_error(ArgumentError) { PWM.new(:led3, unavailable: 1) }
pwm_error(ArgumentError) { PWM.new(:led3, frequency: 440, freq: 440) }
pwm_error(TypeError) { PWM.new(:led3, frequency: nil) }
pwm_error(RangeError) { PWM.new(:led3, frequency: 1) }
pwm_error(RangeError) { PWM.new(:led3, duty: 101) }
raise 'PWM rejected arguments touched backend' unless NativeFixture.backend_calls == before
pwm_error(ArgumentError) { PWM.new(:unknown_led) }
pwm_error(RuntimeError) { PWM.new(:led2) }

[46, 'P1.14', :led3].each do |pin|
  pwm = PWM.new(pin)
  begin
    raise 'PWM started without frequency' unless NativeFixture.pwm_period == 0
    pwm.period_us(2000)
    raise 'incorrect PWM default duty' unless NativeFixture.pwm_pulse == 1000
    pwm.duty(12.5)
    pwm.frequency(2000.0)
    NativeFixture.pwm_service
    raise 'PWM did not keep duty' unless NativeFixture.pwm_period == 500 && NativeFixture.pwm_pulse == 63
    pwm.pulse_width_us(900)
    NativeFixture.pwm_service
    raise 'PWM did not clamp pulse' unless NativeFixture.pwm_pulse == 500
    pwm.frequency(0)
    raise 'PWM did not stop' unless NativeFixture.pwm_period == 0
    pwm_error(RuntimeError) { pwm.pulse_width_us(1) }
    pwm_error(RuntimeError) { PWM.new(:led3) }
    pwm_error(RuntimeError) { GPIO.new(:led3, GPIO::OUT) }
    pwm_error(RuntimeError) { GPIO.read_at(:led3) }
  ensure
    pwm.close
  end
  pwm.close
  pwm_error(RuntimeError) { pwm.frequency(1000) }
end

led = GPIO.new(:led3, GPIO::OUT)
pwm_error(RuntimeError) { PWM.new(:led3) }
led.setmode(GPIO::HIGH_Z)
pwm_error(RuntimeError, 'GPIO is not an output') { GPIO.write_at(:led3, 1) }
NativeFixture.pwm_control(0, 1)
pwm_error(RuntimeError) { PWM.new(:led3, freq: 1000, duty: 25) }
NativeFixture.pwm_control(0, 0)
pwm = PWM.new(:led3, freq: 1000, duty: 25)
raise 'PWM incorrect constructor configuration' unless NativeFixture.pwm_period == 1000 && NativeFixture.pwm_pulse == 250
NativeFixture.pwm_control(1, 0)
pwm.period_us(2000)
pwm.duty(75)
NativeFixture.pwm_service
raise 'PWM applied an update before stop' unless NativeFixture.pwm_period == 1000 && NativeFixture.pwm_pulse == 250
NativeFixture.pwm_control(0, 0)
NativeFixture.pwm_service
raise 'PWM did not apply the latest pending settings' unless NativeFixture.pwm_period == 2000 && NativeFixture.pwm_pulse == 1500
NativeFixture.pwm_control(1, 1)
pwm_error(RuntimeError) { pwm.duty(100) }
raise 'PWM failed update changed output' unless NativeFixture.pwm_pulse == 1500
NativeFixture.pwm_control(1, 0)
pwm.duty(50)
pwm.close
pwm_error(RuntimeError) { GPIO.write_at(:led3, 1) }
pwm_error(RuntimeError) { PWM.new(:led3) }
NativeFixture.pwm_control(0, 0)
pwm = PWM.new(:led3)
pwm.close
$pwm_worker_ready = true
100.times do
  break if $old_pwm
  sleep_ms(1)
end
raise 'PWM worker did not run' unless $old_pwm
pwm_error(RuntimeError) { $old_pwm.duty(50) }
worker = Task.get('pwm_worker')
NativeFixture.pwm_control(1, 0)
worker.terminate
worker.rewind
worker.run
100.times do
  break if $pwm_worker_busy
  sleep_ms(1)
end
raise 'PWM restart did not report busy before stop' unless $pwm_worker_busy
raise 'PWM output changed before stop' unless NativeFixture.pwm_period == 1000
pwm_error(RuntimeError, 'Device busy') { GPIO.write_at(:led3, 1) }
NativeFixture.pwm_control(0, 0)
$pwm_worker_retry = true
100.times do
  break if $pwm_worker_restarted
  sleep_ms(1)
end
raise 'PWM ownership survived task restart' unless $pwm_worker_restarted
pwm_error(RuntimeError) { $old_pwm.duty(25) }
$pwm_worker_done = true
100.times do
  break if worker.status == 'DORMANT'
  sleep_ms(1)
end
pwm = PWM.new(:led3, frequency: 1000)
$old_pwm.close
raise 'stale PWM handle changed replacement' unless NativeFixture.pwm_period == 1000
pwm.close
led.setmode(GPIO::OUT)
led.write(1)
raise 'GPIO unavailable after PWM release' unless led.high?
puts 'PASS: PWM settings, GPIO exclusion and stop acknowledgment'
