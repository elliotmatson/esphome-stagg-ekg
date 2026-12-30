# Home Assistant examples

These use the entity names you get from [`example.yaml`](../example.yaml). Replace
`notify.mobile_app_your_phone`, `person.you` and the dashboard path with your own.
They assume Home Assistant shows temperatures in °F.

- [Live Activity while heating](#live-activity-while-heating)
- [Ask in the morning](#ask-in-the-morning)
- [Dashboard cards](#dashboard-cards)

## Live Activity while heating

For the iOS companion app. It shows progress and a countdown from power-on until
the kettle turns off, plus an alert when the water is ready.

Three things learned the hard way:

- The **first** push must not be silent, or the activity may never appear.
- iOS delays silent updates, so the countdown uses `chronometer`, which ticks on
  the phone between updates.
- The temperature reading lags about 20 seconds, so there is no countdown until
  about 30 seconds in.

```yaml
alias: Kettle Live Activity
mode: restart
triggers:
  - trigger: state
    entity_id: binary_sensor.stagg_kettle_power
    not_from: [unavailable, unknown]
    to: "on"
    id: start
  - trigger: state
    entity_id: binary_sensor.stagg_kettle_power
    from: "on"
    id: end
actions:
  - choose:
      - conditions:
          - condition: trigger
            id: start
        sequence:
          - variables:
              start_temp: "{{ states('sensor.stagg_kettle_water_temperature') | float(70) }}"
              start_ts: "{{ now().timestamp() }}"
          - alias: Update every 30 seconds until the water is ready
            repeat:
              sequence:
                - variables:
                    temp: "{{ states('sensor.stagg_kettle_water_temperature') | float(start_temp) }}"
                    goal: "{{ state_attr('water_heater.stagg_kettle', 'temperature') | float(212) }}"
                    heating_for: "{{ now().timestamp() - start_ts - 20 }}"
                    seconds_left: >-
                      {{ ((goal - temp) * heating_for / (temp - start_temp)) | int
                         if heating_for > 8 and temp - start_temp > 5 and goal > temp else 0 }}
                    push:
                      tag: kettle
                      live_update: true
                      silent: "{{ repeat.index > 1 }}"
                      url: /lovelace/kitchen
                      critical_text: "{{ temp | int }}°F"
                      notification_icon: mdi:kettle-steam
                      notification_icon_color: "#FF5722"
                      progress: >-
                        {{ [[((temp - start_temp) / ([goal - start_temp, 1] | max) * 100) | int, 0] | max, 100] | min }}
                      progress_max: 100
                - action: notify.mobile_app_your_phone
                  data:
                    title: "Kettle · heating to {{ goal | int }}°F"
                    message: >-
                      {{ 'Heating up' if is_state('binary_sensor.stagg_kettle_on_base', 'on') else 'Off the base' }}
                    data: >-
                      {{ dict(push, chronometer=true, when=seconds_left, when_relative=true)
                         if seconds_left > 0 else push }}
                - wait_template: "{{ is_state('binary_sensor.stagg_kettle_target_reached', 'on') }}"
                  timeout: "00:00:30"
              until:
                - condition: or
                  conditions:
                    - condition: state
                      entity_id: binary_sensor.stagg_kettle_target_reached
                      state: "on"
                    - condition: state
                      entity_id: binary_sensor.stagg_kettle_power
                      state: ["off", unavailable, unknown]
          - condition: state
            entity_id: binary_sensor.stagg_kettle_power
            state: "on"
          - action: notify.mobile_app_your_phone
            data:
              title: Kettle is ready
              message: "{{ states('sensor.stagg_kettle_water_temperature') | int(0) }}°F"
              data:
                tag: kettle_ready
                url: /lovelace/kitchen
          - action: notify.mobile_app_your_phone
            data:
              title: Kettle
              message: "Ready at {{ state_attr('water_heater.stagg_kettle', 'temperature') | int(0) }}°F"
              data:
                tag: kettle
                live_update: true
                silent: true
                url: /lovelace/kitchen
                critical_text: Ready
                notification_icon: mdi:kettle
                notification_icon_color: "#4CAF50"
                progress: 100
                progress_max: 100
      - conditions:
          - condition: trigger
            id: end
        sequence:
          - action: notify.mobile_app_your_phone
            data:
              message: clear_notification
              data:
                tag: kettle
          - action: notify.mobile_app_your_phone
            data:
              message: clear_notification
              data:
                tag: kettle_ready
          - if:
              - condition: state
                entity_id: binary_sensor.stagg_kettle_low_water
                state: "on"
            then:
              - action: notify.mobile_app_your_phone
                data:
                  title: Kettle shut off
                  message: It was heating too fast, so it's probably low on water.
                  data:
                    tag: kettle_ready
```

## Ask in the morning

Asks before turning on, and never starts by itself. **It can't tell whether there is
water in the kettle**, so look, or fill it the night before.

Replace the trigger with whatever ends your night: an alarm, a bedtime switch, or a
time.

```yaml
alias: Kettle - Ask in the morning
mode: restart
triggers:
  - trigger: state
    entity_id: input_boolean.bedtime
    from: "on"
    to: "off"
conditions:
  - condition: state
    entity_id: person.you
    state: home
  - condition: state
    entity_id: binary_sensor.stagg_kettle_link
    state: "on"
  - condition: state
    entity_id: binary_sensor.stagg_kettle_power
    state: "off"
actions:
  - variables:
      yes_action: "KETTLE_ON_{{ context.id }}"
      no_action: "KETTLE_NO_{{ context.id }}"
  - action: notify.mobile_app_your_phone
    data:
      title: Good morning
      message: >-
        Turn the kettle on? It's set to
        {{ state_attr('water_heater.stagg_kettle', 'temperature') | int(0) }}°F.
      data:
        tag: kettle_morning
        actions:
          - action: "{{ yes_action }}"
            title: Turn on
          - action: "{{ no_action }}"
            title: Not now
  - wait_for_trigger:
      - trigger: event
        event_type: mobile_app_notification_action
        event_data:
          action: "{{ yes_action }}"
        id: "yes"
      - trigger: event
        event_type: mobile_app_notification_action
        event_data:
          action: "{{ no_action }}"
        id: "no"
      - trigger: state
        entity_id: binary_sensor.stagg_kettle_power
        to: "on"
        id: already_on
    timeout: "01:00:00"
  - action: notify.mobile_app_your_phone
    data:
      message: clear_notification
      data:
        tag: kettle_morning
  - condition: template
    value_template: "{{ wait.trigger is not none and wait.trigger.id == 'yes' }}"
  - action: water_heater.turn_on
    target:
      entity_id: water_heater.stagg_kettle
  - wait_template: "{{ is_state('binary_sensor.stagg_kettle_power', 'on') }}"
    timeout: "00:00:10"
  - if:
      - condition: template
        value_template: "{{ not wait.completed }}"
    then:
      - action: notify.mobile_app_your_phone
        data:
          title: Kettle didn't start
          message: >-
            {{ "It's off its base." if is_state('binary_sensor.stagg_kettle_on_base', 'off')
               else 'It did not confirm turning on.' }}
```

## Dashboard cards

The built-in toggle feature doesn't support water heaters, so this uses two tiles
and shows one at a time. Tap the icon to turn the kettle on or off.

```yaml
- type: tile
  entity: water_heater.stagg_kettle
  name: Kettle
  icon: mdi:power
  state_content: [state, current_temperature]
  features:
    - type: target-temperature
  icon_tap_action:
    action: perform-action
    perform_action: water_heater.turn_on
    target:
      entity_id: water_heater.stagg_kettle
  visibility:
    - condition: state
      entity: binary_sensor.stagg_kettle_power
      state_not: "on"
- type: tile
  entity: water_heater.stagg_kettle
  name: Kettle
  icon: mdi:power
  color: deep-orange
  state_content: [state, current_temperature]
  features:
    - type: target-temperature
  icon_tap_action:
    action: perform-action
    perform_action: water_heater.turn_off
    target:
      entity_id: water_heater.stagg_kettle
  visibility:
    - condition: state
      entity: binary_sensor.stagg_kettle_power
      state: "on"
- type: tile
  entity: select.stagg_kettle_preset
  name: Preset
  features:
    - type: select-options
```
