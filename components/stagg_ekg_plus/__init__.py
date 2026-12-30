"""
Optional: makes a kettle connected through `stagg_ekg` look like the Bluetooth
Stagg EKG+, for apps and integrations written for that model.

Only compiled in when `stagg_ekg_plus:` is in the YAML, and off until its
switch is turned on. The EKG+ has no real authentication, so anyone in
Bluetooth range can control the kettle while the switch is on.
"""
