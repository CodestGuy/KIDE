import QtQuick
import QtQuick.Controls
import QtQuick.Window
import ContestIDE 1.0
import ContestIDE.Backend 1.0
import ContestIDE.Web 1.0

Window {
    width: 1000
    height: 720
    visible: true
    color: "#111318"
    title: "WebView2 probe"

    WebView2Item {
        id: web
        anchors.fill: parent
        profileName: "probe"
        url: "https://example.com"
        onLoadFinished: function(success, error) {
            console.log("WEBVIEW2 finished=" + success + " error=" + error)
            if (success)
                web.runJavaScript("document.title", function(result) {
                    console.log("WEBVIEW2 title=" + result)
                })
        }
        onLastErrorChanged: console.log("WEBVIEW2 error=" + lastError)
        onAvailableChanged: console.log("WEBVIEW2 available=" + available)
    }

    Text {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 10
        text: web.available ? "" : "WebView2 unavailable: " + web.lastError
        color: "white"
    }
}
