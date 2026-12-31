# Changelog

## [1.5.2] – unreleased

- The bundled `smartctl` is now based on the release smartmontools 8.0 (before:
  a development version of it) and says so: `8.0-modified`
- NVMe features: an error while reading a single value is now visible in the raw
  output and in the JSON file
- SATA drives in USB adapters for NVMe and SATA drives (e.g. with the chip Realtek
  RTL9210B) are recognised
- Drive database 8.0/6398: new drives from Innodisk, Verbatim and Western Digital, a new
  USB adapter, and USB adapters with the chip JMicron JMS581 are now asked in
  a safer order

## [1.5.1] – 2026-12-29

First release.
