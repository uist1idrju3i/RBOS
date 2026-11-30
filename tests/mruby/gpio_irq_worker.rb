sleep_ms(1) until $gpio_irq_worker_start
$gpio_irq_worker = Task.get
input = $gpio_irq_restart_input || GPIO.new(:gpio_irq0, GPIO::IN)
input.irq(trigger: GPIO::FALLING)
$gpio_irq_handle = input
sleep_ms(1) until $gpio_irq_worker_finish
