/// Embedded full-screen launcher for **Quds Horizon 3D** inside **Quds Arcade**,
/// providing a sleek floating return button back to the arcade catalog.
library;

import 'package:flutter/material.dart';
import 'package:quds_horizon_3d/main.dart' as horizon;

class HorizonArcadeLauncherPage extends StatelessWidget {
  const HorizonArcadeLauncherPage({
    super.key,
    required this.isArabic,
  });

  final bool isArabic;

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: const Color(0xFF020617),
      body: Stack(
        fit: StackFit.expand,
        children: [
          horizon.buildHorizonApp(null, null),
          Positioned(
            top: 0,
            left: isArabic ? 12 : null,
            right: isArabic ? null : 12,
            child: SafeArea(
              bottom: false,
              child: Padding(
                padding: const EdgeInsets.only(top: 52),
                child: Material(
                  color: Colors.transparent,
                  child: InkWell(
                    key: const Key('horizon_back_to_arcade_btn'),
                    borderRadius: BorderRadius.circular(20),
                    onTap: () => Navigator.of(context).pop(),
                    child: Container(
                      padding: const EdgeInsets.symmetric(
                        horizontal: 11,
                        vertical: 6,
                      ),
                      decoration: BoxDecoration(
                        color: const Color(0xCC060C1C),
                        borderRadius: BorderRadius.circular(20),
                        border: Border.all(
                          color: const Color(0xAA06B6D4),
                          width: 1.1,
                        ),
                        boxShadow: const [
                          BoxShadow(
                            color: Color(0x5506B6D4),
                            blurRadius: 12,
                          ),
                        ],
                      ),
                      child: Row(
                        mainAxisSize: MainAxisSize.min,
                        children: [
                          const Icon(
                            Icons.sports_esports_rounded,
                            size: 15,
                            color: Color(0xFF38BDF8),
                          ),
                          const SizedBox(width: 5),
                          Text(
                            isArabic ? 'الأركيد' : 'Arcade',
                            style: const TextStyle(
                              color: Colors.white,
                              fontSize: 11.5,
                              fontWeight: FontWeight.w800,
                            ),
                          ),
                        ],
                      ),
                    ),
                  ),
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }
}
