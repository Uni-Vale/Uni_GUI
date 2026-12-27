import QtQuick
import QtQuick.Layouts
import ".."

Text {
    property var node
    readonly property var p: node.p
    readonly property bool fills: true
    text: p.text
    textFormat: Text.PlainText
    wrapMode: Text.Wrap
    verticalAlignment: Text.AlignVCenter
    horizontalAlignment: p.align === "center" ? Text.AlignHCenter : (p.align === "right" ? Text.AlignRight : Text.AlignLeft)
    color: Theme.pick(p.color, p.style === "caption" ? Theme.textMuted : (p.style === "body" ? Theme.textSecondary : Theme.textPrimary))
    font.family: p.style === "mono" ? Theme.monoFamily : Theme.fontFamily
    font.pixelSize: ({ title: 24, heading: 16, body: 12, caption: 10, mono: 11 })[p.style] || 12
    font.weight: p.style === "title" || p.style === "heading" ? Font.DemiBold : Font.Normal
}
