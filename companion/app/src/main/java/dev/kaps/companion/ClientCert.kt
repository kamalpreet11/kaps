package dev.kaps.companion

import java.io.ByteArrayInputStream
import java.security.KeyFactory
import java.security.KeyStore
import java.security.PrivateKey
import java.security.cert.CertificateFactory
import java.security.cert.X509Certificate
import java.security.spec.PKCS8EncodedKeySpec
import java.time.ZoneOffset
import java.util.Base64
import javax.net.ssl.KeyManagerFactory

/**
 * The phone's MQTT client certificate: one PEM file holding the certificate and
 * its PKCS#8 key, as the platform's `bin/mqtt-ca bundle` writes it. The broker's
 * TLS front door checks it before the login is even read.
 */
class ClientCert private constructor(val certificate: X509Certificate, private val key: PrivateKey) {

    /** The broker user it was issued for. */
    val name: String get() = Regex("CN=([^,]+)").find(certificate.subjectX500Principal.name)?.groupValues?.get(1) ?: "?"

    /** "kaps-phone, until 2029-12-19" */
    val summary: String get() = "$name, until ${certificate.notAfter.toInstant().atZone(ZoneOffset.UTC).toLocalDate()}"

    /** For HiveMQ's TLS config. */
    fun keyManagerFactory(): KeyManagerFactory {
        val ks = KeyStore.getInstance("PKCS12").apply {
            load(null, null)
            setKeyEntry("client", key, NO_PASSWORD, arrayOf(certificate))
        }
        return KeyManagerFactory.getInstance(KeyManagerFactory.getDefaultAlgorithm()).apply { init(ks, NO_PASSWORD) }
    }

    companion object {
        private val NO_PASSWORD = CharArray(0)

        /** Parses a bundle, or throws [IllegalArgumentException] saying what is wrong with it. */
        fun parse(pem: String): ClientCert {
            val certBlock = block(pem, "CERTIFICATE") ?: throw IllegalArgumentException("No certificate in the file")
            val keyBlock = block(pem, "PRIVATE KEY")
                ?: if ("EC PRIVATE KEY" in pem || "RSA PRIVATE KEY" in pem) throw IllegalArgumentException("Key must be PKCS#8: use bin/mqtt-ca bundle")
                else throw IllegalArgumentException("No private key in the file")
            val cert = CertificateFactory.getInstance("X.509")
                .generateCertificate(ByteArrayInputStream(certBlock)) as X509Certificate
            val spec = PKCS8EncodedKeySpec(keyBlock)
            val key = runCatching { KeyFactory.getInstance(cert.publicKey.algorithm).generatePrivate(spec) }
                .getOrElse { throw IllegalArgumentException("Private key can't be read") }
            return ClientCert(cert, key)
        }

        private fun block(pem: String, type: String): ByteArray? {
            val m = Regex("-----BEGIN $type-----([A-Za-z0-9+/=\\s]+)-----END $type-----").find(pem) ?: return null
            return Base64.getMimeDecoder().decode(m.groupValues[1])
        }
    }
}
