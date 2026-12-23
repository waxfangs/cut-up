# The small part of FFmpeg CUT-UP needs: unpacking the camera's MJPEG pictures and scaling them.
FF_CONFIG="--disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network
 --disable-avdevice --disable-avfilter --disable-postproc --disable-swresample --disable-debug
 --enable-static --disable-shared --enable-pic
 --enable-avcodec --enable-avformat --enable-avutil --enable-swscale
 --enable-decoder=mjpeg --enable-parser=mjpeg --enable-encoder=mjpeg"
