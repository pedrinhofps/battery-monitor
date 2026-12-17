import QtQuick

Canvas {
    id: icon
    required property string kind
    required property color ink
    implicitWidth: 24
    implicitHeight: width
    onInkChanged: requestPaint()
    onKindChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.scale(width/24, height/24)
        c.strokeStyle = ink
        c.fillStyle = ink
        c.lineWidth = 1.7
        c.lineCap = "round"
        c.lineJoin = "round"
        function path(d, solid) {
            c.beginPath()
            c.path = d
            if (solid) c.fill(); else c.stroke()
        }
        function box(x,y,w,h,r) {
            c.beginPath()
            c.roundedRect(x,y,w,h,r,r)
            c.stroke()
        }
        function circle(x,y,r) {
            c.beginPath()
            c.arc(x,y,r,0,Math.PI*2)
            c.stroke()
        }
        switch (kind) {
        case "logo":
            path("M13.6 1.5 L4.7 13 H11 L9.8 22.5 19.7 9.6 H13 Z",true); break
        case "mouse":
            box(5,2,14,20,7); path("M12 6 V10"); break
        case "earbuds":
            // Original mirrored SVG outlines on the same 24-unit grid as the other glyphs.
            for (let i = 0; i < 2; ++i) {
                c.save()
                if (i) { c.translate(24, 0); c.scale(-1, 1) }
                path("M2 7 A4.5 4.5 0 0 1 6.5 2.5 H8 Q10 2.5 10 4.5 V9 Q10 11 8 11 H6 V19.5 A1.75 1.75 0 0 1 2.5 19.5 V10 Q2 8.5 2 7 Z")
                path("M7 5.7 V7.8")
                c.restore()
            }
            break
        case "headset":
            path("M3 14 V11 A9 9 0 0 1 21 11 V16")
            box(3,12,4.8,8,2); box(16.2,12,4.8,8,2); break
        case "keyboard":
            box(1.5,5,21,14,2.5)
            c.lineWidth = 1.5
            for (let x=5;x<21;x+=3.5)
                for (let y=9;y<14;y+=3) path("M"+x+" "+y+" h0.25")
            path("M8 15.3 H16"); break
        case "devices":
            box(2,4,15,12,2); box(15,9,7,12,1.5); path("M6 20 H11 M9 16 V20"); break
        case "widget":
            box(3,3,7,7,1.4);box(14,3,7,7,1.4);box(3,14,7,7,1.4);box(14,14,7,7,1.4);break
        case "bell":
            path("M5 10 A7 7 0 0 1 19 10 C19 15 21 15 21 17 H3 C3 15 5 15 5 10 M10 21 Q12 23 14 21");break
        case "settings":
            circle(12,12,3.3)
            path("M10 2 H14 L15 5 17 6 20 5 22 9 20 11 V13 L22 15 20 19 17 18 15 19 14 22 H10 L9 19 7 18 4 19 2 15 4 13 V11 L2 9 4 5 7 6 9 5 Z");break
        case "lock": box(5,10,14,11,2);path("M8 10 V7 A4 4 0 0 1 16 7 V10");break
        case "light":
            circle(12,12,4)
            for(let i=0;i<8;i++){c.translate(12,12);c.rotate(Math.PI/4);c.translate(-12,-12);path("M12 2 V4")};break
        case "dark":path("M20.8 14 A9 9 0 1 1 10 3.2 A8 8 0 0 0 20.8 14 Z");break
        case "system":box(2,4,20,13,2);path("M8 21 H16 M12 17 V21");break
        case "bluetooth":path("M6 6 L18 17 12 22 V2 L18 7 6 18");break
        case "clock":circle(12,12,9);path("M12 7 V12 L16 14");break
        case "usb":path("M9 3 V8 M15 3 V8 M6 8 H18 V11 A6 6 0 0 1 6 11 Z M12 17 V22");break
        case "wireless":path("M3 9 Q12 0 21 9 M6.5 12.5 Q12 7 17.5 12.5 M10 16 Q12 14 14 16 M12 19 V19.1");break
        case "phone":box(6,2,12,20,2);path("M11 18 H13");break
        case "speaker":box(5,2,14,20,2);circle(12,14,4);circle(12,6,0.6);break
        case "gamepad":path("M8 6 H16 Q20 6 21 11 L22 17 Q21 22 16 16 H8 Q3 22 2 17 L3 11 Q4 6 8 6 Z M6 11 H10 M8 9 V13 M15 12 h0.1 M18 10 h0.1");break
        case "offline":circle(12,12,9);path("M12 7 V13 M12 17 v0.1");break
        default:box(2,6,18,12,2);path("M23 10 V14 M6 10 V14");break
        }
    }
}
