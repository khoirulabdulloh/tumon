package com.skillshub.tumon

import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import java.math.BigInteger
import java.net.Socket
import java.security.KeyPairGenerator
import java.security.KeyStore
import java.security.Principal
import java.security.PrivateKey
import java.security.SecureRandom
import java.security.cert.X509Certificate
import java.security.spec.ECGenParameterSpec
import javax.net.ssl.SSLContext
import javax.net.ssl.SSLEngine
import javax.net.ssl.X509ExtendedKeyManager
import javax.security.auth.x500.X500Principal

/**
 * The phone's TLS identity (docs/phone-protocol.md, version 2): an EC P-256 key made once in the Android Keystore,
 * which never leaves it, with a self-signed certificate. Tumon on the laptop remembers this certificate after the
 * code was right once, so the same key must be kept: it is only made again if the app's data is cleared.
 */
object TlsIdentity {
    private const val ALIAS = "tumon-tls"
    private const val KEYSTORE = "AndroidKeyStore"

    /** A TLS server context that presents the phone's certificate. Makes the key the first time. */
    fun serverContext(): SSLContext {
        val store = KeyStore.getInstance(KEYSTORE).apply { load(null) }
        if (!store.containsAlias(ALIAS)) makeKey()
        val key = store.getKey(ALIAS, null) as PrivateKey
        val certificate = store.getCertificate(ALIAS) as X509Certificate
        return SSLContext.getInstance("TLS").apply {
            init(arrayOf(FixedKeyManager(key, arrayOf(certificate))), null, SecureRandom())
        }
    }

    /** The protocols to allow on the server socket: TLS 1.3 and 1.2, whichever this phone has. */
    fun protocols(supported: Array<String>): Array<String> =
        arrayOf("TLSv1.3", "TLSv1.2").filter { it in supported }.toTypedArray()

    private fun makeKey() {
        val spec = KeyGenParameterSpec.Builder(ALIAS, KeyProperties.PURPOSE_SIGN)
            .setAlgorithmParameterSpec(ECGenParameterSpec("secp256r1"))
            .setDigests(
                KeyProperties.DIGEST_NONE,
                KeyProperties.DIGEST_SHA256,
                KeyProperties.DIGEST_SHA384,
                KeyProperties.DIGEST_SHA512,
            )
            .setCertificateSubject(X500Principal("CN=Tumon phone"))
            .setCertificateSerialNumber(BigInteger(63, SecureRandom()).add(BigInteger.ONE))
            .build()
        KeyPairGenerator.getInstance(KeyProperties.KEY_ALGORITHM_EC, KEYSTORE).apply {
            initialize(spec)
            generateKeyPair()
        }
    }

    /** Always presents the one key and certificate; the phone never acts as a TLS client. */
    private class FixedKeyManager(
        private val key: PrivateKey,
        private val chain: Array<X509Certificate>,
    ) : X509ExtendedKeyManager() {
        override fun chooseServerAlias(keyType: String?, issuers: Array<out Principal>?, socket: Socket?) = ALIAS
        override fun chooseEngineServerAlias(keyType: String?, issuers: Array<out Principal>?, engine: SSLEngine?) =
            ALIAS
        override fun getServerAliases(keyType: String?, issuers: Array<out Principal>?) = arrayOf(ALIAS)
        override fun getCertificateChain(alias: String?) = if (alias == ALIAS) chain else null
        override fun getPrivateKey(alias: String?) = if (alias == ALIAS) key else null
        override fun getClientAliases(keyType: String?, issuers: Array<out Principal>?): Array<String>? = null
        override fun chooseClientAlias(keyType: Array<out String>?, issuers: Array<out Principal>?, socket: Socket?):
            String? = null
    }
}
