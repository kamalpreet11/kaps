package dev.kaps.companion

import org.junit.Assert.assertEquals
import org.junit.Test

class SetupTest {
    // A throwaway self-signed certificate made for this test, put together here so
    // no key sits in the repository as a file.
    private val pem = TestCertificate.pem
    private val lines = "mqtt.url = wss://mqtt.example.com/\nmqtt.user = kaps-phone\nmqtt.password = ab=/+==\n"
    private fun problem(text: String) = runCatching { Setup.parse(text) }.exceptionOrNull()?.message

    @Test fun one_file_holds_the_login_and_the_certificate() {
        val s = Setup.parse("# Kaps\n$lines$pem")
        assertEquals("mqtt.example.com", s.host)
        assertEquals("kaps-phone", s.user)
        assertEquals("ab=/+==", s.password)
        assertEquals("test-client", s.certificate.name)
    }

    @Test fun windows_line_ends_are_fine() = assertEquals("kaps-phone", Setup.parse("$lines$pem".replace("\n", "\r\n")).user)

    @Test fun it_says_what_is_missing() {
        assertEquals("No mqtt.password in the file", problem("mqtt.url = wss://x/\nmqtt.user = u\n$pem"))
        assertEquals("No certificate in the file", problem(lines))
        assertEquals("No private key in the file", problem(lines + pem.substringBefore("-----BEGIN PRIVATE")))
    }

    @Test fun only_an_encrypted_address_will_do() =
        assertEquals("mqtt.url must start with wss://", problem(lines.replace("wss:", "ws:") + pem))
}
