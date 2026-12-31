package dev.kaps.companion

import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.runBlocking
import kotlinx.coroutines.withTimeout
import org.junit.Assert.assertEquals
import org.junit.Test
import java.net.InetAddress
import java.net.ServerSocket
import java.util.concurrent.atomic.AtomicInteger

/** Against a server on this machine that drops every connection, as a broker that is down does. */
class BrokerTest {
    private val attempts = AtomicInteger()

    private fun withBroker(test: suspend CoroutineScope.(Broker) -> Unit) = runBlocking {
        ServerSocket(0, 50, InetAddress.getByName("127.0.0.1")).use { server ->
            Thread { runCatching { while (true) server.accept().also { attempts.incrementAndGet() }.close() } }.apply { isDaemon = true }.start()
            val setup = Setup.parse("mqtt.url = wss://127.0.0.1:${server.localPort}/\nmqtt.user = u\nmqtt.password = p\n${TestCertificate.pem}")
            val broker = Broker { setup }
            val running = launch(Dispatchers.Default) { broker.stayConnected() }
            try { test(broker) } finally { running.cancelAndJoin() }
        }
    }

    private suspend fun Broker.waitFor(state: Link) = withTimeout(10_000) { link.first { it == state } }

    /** Long enough for a loop to show itself: the first wait between attempts used to be 2 seconds. */
    private suspend fun quietly() = delay(3_000)

    @Test fun a_failed_connection_is_not_tried_again() = withBroker { broker ->
        broker.network(1)
        broker.waitFor(Link.FAILED)
        quietly()
        assertEquals(1, attempts.get())
        assertEquals(Link.FAILED, broker.link.value)
    }

    @Test fun reconnect_makes_one_more_attempt() = withBroker { broker ->
        broker.network(1)
        broker.waitFor(Link.FAILED)
        broker.reconnect()
        quietly()
        assertEquals(2, attempts.get())
        assertEquals(Link.FAILED, broker.link.value)
    }

    @Test fun a_new_network_or_a_check_does_not_undo_a_failure() = withBroker { broker ->
        broker.network(1)
        broker.waitFor(Link.FAILED)
        broker.network(2)
        broker.check()
        quietly()
        assertEquals(1, attempts.get())
        assertEquals(Link.FAILED, broker.link.value)
    }

    @Test fun without_a_network_it_waits_and_then_tries_once() = withBroker { broker ->
        delay(500)
        assertEquals(Link.OFFLINE, broker.link.value)
        assertEquals(0, attempts.get())
        broker.network(1)
        broker.waitFor(Link.FAILED)
        assertEquals(1, attempts.get())
    }

    @Test fun losing_the_connection_on_the_same_network_is_a_failure() = assertEquals(Next.STOP, afterDrop(was = 1, now = 1))
    @Test fun another_network_gets_one_attempt() = assertEquals(Next.CONNECT, afterDrop(was = 1, now = 2))
    @Test fun no_network_means_waiting() = assertEquals(Next.WAIT, afterDrop(was = 1, now = null))
}
