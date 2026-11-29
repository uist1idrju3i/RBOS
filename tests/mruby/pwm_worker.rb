sleep_ms(1) until $pwm_worker_ready
worker = Task.get
worker.name = 'pwm_worker'
if $old_pwm
  $restarted_pwm = PWM.new(:led3, frequency: 2000)
  $pwm_worker_restarted = true
else
  $old_pwm = PWM.new(:led3, frequency: 1000)
end
sleep_ms(1) until $pwm_worker_done
