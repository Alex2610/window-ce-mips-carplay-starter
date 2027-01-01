# Licences / Licenze

| Part | Licence |
|---|---|
| The original project: everything not named below | MIT, [LICENSE](LICENSE) |
| Android Auto: `aa/` (without Mbed TLS), `samples/aa_*`, `samples/aadrv` | GPL 3 or later, [LICENSE-GPL-3.0](LICENSE-GPL-3.0) |
| Mbed TLS 2.28 in `aa/tls/library` and `aa/tls/include/mbedtls`. Changed: `gcm.c`, `ssl_msg.c`, `gcm.h`, each says so at the top | Apache 2.0, [aa/tls/LICENSE](aa/tls/LICENSE) |

**English.** The programs built from these parts together (`aa_run`, `aa_usb`, `aa_button`, `aa_boot`, `aa_sound`, `aa_mic`, `aadrv`) are under the GPL 3 or later as a whole. Whoever passes them on, changed or not, has to offer the source under the same licence. The protocol was learned from projects under the GPL 3 (aasdk, OpenAuto, openauto-prodigy); no code of theirs was copied in knowingly. The GPL was chosen for this part to be on the safe side. Until 1 January 2027 this part was published under the MIT licence; copies from then keep it. No certificate, no private key and no factory file is included.

**Italiano.** I programmi costruiti con queste parti insieme (`aa_run`, `aa_usb`, `aa_button`, `aa_boot`, `aa_sound`, `aa_mic`, `aadrv`) sono nel complesso sotto GPL 3 o successiva. Chi li distribuisce, modificati o no, deve offrire il codice sorgente con la stessa licenza. Il protocollo è stato imparato da progetti sotto GPL 3 (aasdk, OpenAuto, openauto-prodigy); nessun loro codice è stato copiato consapevolmente. La GPL è stata scelta per questa parte per prudenza. Fino al 1 gennaio 2027 questa parte era pubblicata con licenza MIT; le copie di allora la mantengono. Non è incluso nessun certificato, nessuna chiave privata e nessun file di fabbrica.
