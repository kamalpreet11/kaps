/* Kaps's changes to TF-PSA-Crypto's default configuration (TF_PSA_CRYPTO_USER_CONFIG_FILE). */

/* More than one thread may use TLS (the network queue now, MQTT later). */
#define MBEDTLS_THREADING_C
#define MBEDTLS_THREADING_PTHREAD

/* iOS 4 has no clock_gettime; lib/kaps/tls.c provides mbedtls_ms_time(). */
#define MBEDTLS_PLATFORM_MS_TIME_ALT
