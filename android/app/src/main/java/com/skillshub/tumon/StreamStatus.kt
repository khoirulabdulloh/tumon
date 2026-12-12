package com.skillshub.tumon

import android.os.Handler
import android.os.Looper

/** What the app is doing, shared between the service and the screen. Listeners are called on the main thread. */
object StreamStatus {
    enum class State {
        STOPPED,       // Start is off: nothing listens, the camera is closed
        WAITING,       // listening for Tumon; the camera is closed until a laptop connects
        SENDING,       // a laptop is connected and the camera is sending
        PROBLEM,       // the camera or the network could not be used
    }

    @Volatile var state = State.STOPPED
        private set
    @Volatile var detail: String = ""  // a camera or network error, for the PROBLEM state
        private set
    @Volatile var laptop: String = ""  // the connected laptop's address, while SENDING
        private set

    private val main = Handler(Looper.getMainLooper())
    private val listeners = mutableSetOf<() -> Unit>()

    fun set(state: State, detail: String = "", laptop: String = "") {
        this.state = state
        this.detail = detail
        this.laptop = laptop
        main.post { listeners.toList().forEach { it() } }
    }

    /** Tells the screen that something it shows changed (for example the camera chosen from the laptop). */
    fun changed() {
        main.post { listeners.toList().forEach { it() } }
    }

    fun listen(listener: () -> Unit) {
        listeners += listener
    }

    fun forget(listener: () -> Unit) {
        listeners -= listener
    }
}
