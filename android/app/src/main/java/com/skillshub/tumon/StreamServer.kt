package com.skillshub.tumon

import java.io.DataInputStream
import java.io.IOException
import java.net.InetSocketAddress
import java.net.ServerSocket
import java.net.Socket
import java.util.concurrent.LinkedBlockingDeque
import java.util.concurrent.TimeUnit
import javax.net.ssl.SSLServerSocket
import javax.net.ssl.SSLSocket

/**
 * Listens for Tumon on the laptop (docs/phone-protocol.md, version 2: everything inside TLS with the phone's own
 * certificate, see [TlsIdentity]). One laptop at a time, and only one that gives the code.
 * [onLaptop] is called when a laptop is accepted (start the camera) and with null when it has gone (stop it).
 */
class StreamServer(
    private val port: Int,
    private val code: () -> String,
    private val guard: PairingGuard,
    private val onLaptop: (Session?) -> Unit,
) {
    @Volatile private var server: ServerSocket? = null
    @Volatile private var current: Session? = null
    private var thread: Thread? = null

    /** Throws if the port cannot be opened (for example another app uses it) or the TLS key cannot be made. */
    fun start() {
        val context = TlsIdentity.serverContext()
        val socket = context.serverSocketFactory.createServerSocket() as SSLServerSocket
        socket.enabledProtocols = TlsIdentity.protocols(socket.supportedProtocols)
        socket.needClientAuth = false
        socket.reuseAddress = true
        socket.bind(InetSocketAddress(port))
        server = socket
        thread = Thread({ acceptLoop(socket) }, "Tumon server").also { it.start() }
    }

    fun stop() {
        try {
            server?.close()
        } catch (_: IOException) {
        }
        current?.close()
        thread?.join(2000)
    }

    private fun acceptLoop(socket: ServerSocket) {
        while (!socket.isClosed) {
            val client = try {
                socket.accept()
            } catch (_: IOException) {
                break
            }
            // Each laptop is answered on its own thread, so a silent one cannot block the others.
            Thread({ greet(client) }, "Tumon hello").start()
        }
    }

    private fun greet(client: Socket) {
        try {
            client.tcpNoDelay = true
            client.soTimeout = 5000  // the TLS handshake and the hello must come quickly
            (client as? SSLSocket)?.startHandshake()
            val hello = ByteArray(PhoneProtocol.HELLO_SIZE)
            DataInputStream(client.getInputStream()).readFully(hello)
            val given = PhoneProtocol.codeFromHello(hello)
            if (given == null) {  // not Tumon: say nothing
                client.close()
                return
            }
            val session: Session
            synchronized(this) {
                val status = if (current != null) PhoneProtocol.STATUS_BUSY else guard.check(given, code())
                client.getOutputStream().write(PhoneProtocol.reply(status, WIDTH, HEIGHT))
                if (status != PhoneProtocol.STATUS_OK) {
                    client.close()
                    return
                }
                client.soTimeout = 0
                session = Session(client) {
                    synchronized(this) { if (current === it) current = null }
                    onLaptop(null)
                }
                current = session
            }
            onLaptop(session)
            session.run()
        } catch (_: IOException) {  // includes a hello that did not come in time
            try {
                client.close()
            } catch (_: IOException) {
            }
        }
    }

    /** One connected laptop: coded pictures are queued here and sent on the connection's thread. */
    class Session(private val socket: Socket, private val onClosed: (Session) -> Unit) {
        val address: String = socket.inetAddress?.hostAddress ?: ""
        private val queue = LinkedBlockingDeque<Triple<Int, Long, ByteArray>>()
        @Volatile private var closed = false
        @Volatile private var dropping = false
        /** Called when pictures had to be dropped: the encoder should make a key frame. */
        @Volatile var onDropped: (() -> Unit)? = null

        /** Called by the encoder. Never blocks: on a slow network old pictures are dropped until the next key frame. */
        fun offer(flags: Int, timestampUs: Long, data: ByteArray) {
            if (closed) return
            val config = flags and PhoneProtocol.FLAG_CONFIG != 0
            val key = flags and PhoneProtocol.FLAG_KEY_FRAME != 0
            if (!config && !key && (dropping || queue.size >= MAX_QUEUED)) {
                if (!dropping) {
                    dropping = true
                    onDropped?.invoke()
                }
                return
            }
            if (key) dropping = false
            queue.offer(Triple(flags, timestampUs, data))
        }

        fun run() {
            try {
                val out = socket.getOutputStream().buffered(64 * 1024)
                while (!closed) {
                    val item = queue.poll(1, TimeUnit.SECONDS)
                    if (item == null) {  // keep-alive, so the laptop knows the phone is still there
                        out.write(PhoneProtocol.header(0, 0, 0))
                    } else {
                        out.write(PhoneProtocol.header(item.third.size, item.first, item.second))
                        out.write(item.third)
                    }
                    if (queue.isEmpty()) out.flush()
                }
            } catch (_: IOException) {
            } catch (_: InterruptedException) {
            } finally {
                close()
            }
        }

        @Synchronized
        fun close() {
            if (closed) return
            closed = true
            try {
                socket.close()
            } catch (_: IOException) {
            }
            onClosed(this)
        }

        private companion object {
            const val MAX_QUEUED = 10
        }
    }

    companion object {
        const val WIDTH = 1280
        const val HEIGHT = 720
    }
}
