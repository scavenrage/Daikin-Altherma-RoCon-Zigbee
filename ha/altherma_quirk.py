"""Scavenrage AlthermaBridge (Daikin Altherma via bus CAN RoCon): nomi e classi delle entità.

Firmware: firmware/main/zigbee.c. Analog Output / Analog Input / Binary Input prendono il nome
dall'attributo description; i sensori di temperatura (cluster Temperature Measurement) non
hanno description, quindi il nome lo dà questa quirk. Endpoint 20-23: interruttori virtuali.
Endpoint 50: Standby della RoCon (per i periodi di assenza).
Firme QuirkBuilder.change_entity_metadata verificate su zha-device-handlers dev (26/11/2026).
"""

from zigpy.zcl.clusters.general import AnalogInput, OnOff
from zigpy.zcl.clusters.measurement import TemperatureMeasurement

from zhaquirks.builder import QuirkBuilder, SensorDeviceClass, SensorStateClass


def _name_switch(builder, endpoint_id, key, name, enabled=True):
    """Dà un nome all'interruttore On/Off dell'endpoint."""
    return builder.change_entity_metadata(
        endpoint_id=endpoint_id,
        cluster_id=OnOff.cluster_id,
        new_primary=False,
        new_translation_key=key,
        new_fallback_name=name,
        new_entity_registry_enabled_default=enabled,
    )


def _name_temperature(builder, endpoint_id, key, name):
    """Dà un nome al sensore di temperatura dell'endpoint."""
    return builder.change_entity_metadata(
        endpoint_id=endpoint_id,
        cluster_id=TemperatureMeasurement.cluster_id,
        new_translation_key=key,
        new_fallback_name=name,
    )


def _counter(builder, endpoint_id, device_class, key, name):
    """Contatore crescente (energia, ore): utilizzabile nella dashboard Energia/statistiche.

    Il nome va dato qui: con una device_class e senza nome HA mostra il nome della classe
    ("Energy", "Duration") al posto della description inviata dal firmware.
    """
    return builder.change_entity_metadata(
        endpoint_id=endpoint_id,
        cluster_id=AnalogInput.cluster_id,
        new_device_class=device_class,
        new_state_class=SensorStateClass.TOTAL_INCREASING,
        new_translation_key=key,
        new_fallback_name=name,
    )


builder = QuirkBuilder("Scavenrage", "AlthermaBridge")

# Temperature (EP5 acqua calda, EP12-16 riscaldamento ed esterna RoCon)
builder = _name_temperature(builder, 5, "dhw_temperature", "Temperatura acqua calda")
builder = _name_temperature(builder, 12, "flow_temperature", "Mandata")
builder = _name_temperature(builder, 13, "return_temperature", "Ritorno")
builder = _name_temperature(builder, 14, "flow_temperature_backup_heater", "Mandata dopo resistenza")
builder = _name_temperature(builder, 15, "target_flow_temperature", "Mandata richiesta")
builder = _name_temperature(builder, 16, "outside_temperature", "Temperatura esterna RoCon")

# Contatori: ore di funzionamento del compressore (EP25), energia prodotta (EP26-28)
builder = _counter(builder, 25, SensorDeviceClass.DURATION, "compressor_hours", "Ore compressore")
builder = _counter(builder, 26, SensorDeviceClass.ENERGY, "energy_heating", "Energia riscaldamento")
builder = _counter(builder, 27, SensorDeviceClass.ENERGY, "energy_dhw", "Energia ACS")
# EP28 = QWP del manuale RoCon (pag. 51): cresce quanto riscaldamento + ACS (verificato 26-27/11),
# ma conta da un azzeramento di causa sconosciuta, quindi è minore della somma delle due parti
builder = _counter(builder, 28, SensorDeviceClass.ENERGY, "energy_total", "Energia totale")
# EP34-35 calore prodotto dalla resistenza in riscaldamento e per l'ACS. Contatori a 16 bit sul
# bus (max 65535 kWh): un eventuale azzeramento è gestito da TOTAL_INCREASING. EP33 (energia
# elettrica) è stato tolto il 30/11: sull'unità dell'autore valeva sempre 32768 (0x8000).
builder = _counter(builder, 34, SensorDeviceClass.ENERGY, "energy_backup_heating", "Energia resistenza riscaldamento")
builder = _counter(builder, 35, SensorDeviceClass.ENERGY, "energy_backup_dhw", "Energia resistenza ACS")
# EP36 setpoint ambiente (T-Room 1 Setpoint, sposta la curva in parallelo) e EP37 limite di
# riscaldamento giorno (T-Outside lim day): in sola lettura, nome dalla description del firmware.

# EP32 = "Slope Offset" del manuale RoCon (pag. 54): rialzo della mandata della pompa di calore
# rispetto a quella richiesta da un circuito MISCELATO (0-50 K, fabbrica 5 K). Non sposta la curva
# del circuito diretto. Visto in HA il 30/11: per gli Analog Input il nome mostrato resta la
# description del firmware ("Slope Offset"), il fallback_name della quirk non viene usato.
builder = builder.change_entity_metadata(
    endpoint_id=32,
    cluster_id=AnalogInput.cluster_id,
    new_translation_key="mixer_flow_offset",
    new_fallback_name="Offset mandata circuito miscelato",
)

# Interruttori virtuali di manutenzione (abilitati):
# EP20 = BLE (riavvia in modalità aggiornamento via Bluetooth),
# EP21 = PROG (modalità programmazione / download seriale),
# EP22 = RESCRED (cancella le credenziali Zigbee),
# EP23 = LOG (log via BLE: ON attiva e resta attivo anche dopo i riavvii, OFF o BOOT breve lo spegne).
builder = _name_switch(builder, 20, "ble_update", "BLE")
builder = _name_switch(builder, 21, "programming_mode", "PROG")
builder = _name_switch(builder, 22, "zigbee_factory_reset", "RESCRED")
builder = _name_switch(builder, 23, "ble_log", "LOG")

# EP50 = Standby: ON mette la RoCon in standby (resta solo l'antigelo, manuale p. 48),
# OFF rimette il modo operativo di prima (riscaldamento se il bridge non l'ha ancora letto).
builder = _name_switch(builder, 50, "standby", "Standby")

builder.add_to_registry()
