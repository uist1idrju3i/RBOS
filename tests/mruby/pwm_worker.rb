sleep_ms(1) until $pwm_worker_ready
$old_pwm = PWM.new(:led3, frequency: 1000)
