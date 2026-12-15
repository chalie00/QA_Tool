#include "ffmpegDecoder.h"
#include "streamRecorder.h"

#include <QByteArray>
#include <QDebug>
#include <QMutexLocker>

#include <cerrno>
#include <chrono>
#include <filesystem>
#include <utility>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/error.h>
#include <libswscale/swscale.h>
}

namespace {
QString ffmpegErr(const char* stage, int err) {
    char text[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(err, text, sizeof(text));

    return QStringLiteral("%1: %2").arg(QString::fromUtf8(stage), QString::fromUtf8(text));
}
}  // namespace

FfmpegDecoder::FfmpegDecoder(const QUrl& url, QObject* parent) : QThread(parent), m_url(url) {
}
FfmpegDecoder::~FfmpegDecoder() {
    requestStop();
    wait();
}
void FfmpegDecoder::requestStop() {
    m_stopRequest.store(true);
}

QImage FfmpegDecoder::getLastImg() {
    QMutexLocker locker(&m_frameMutex);

    QImage result = std::move(m_lastFrame);
    m_lastFrame = QImage();
    return result;
}

// Recoder
bool FfmpegDecoder::requestRecordingStart(const QString& path) {
    QMutexLocker locker(&m_recordingMutex);
    if (!m_recordingAvailable || m_recordingBusy || m_stopRequest.load() || path.isEmpty()) return false;

    m_recordingStartPath = path;
    m_recordingStopRequested = false;
    m_recordingBusy = true;

    return true;
}

void FfmpegDecoder::requestRecordingStop() {
    QMutexLocker locker(&m_recordingMutex);

    if (m_recordingBusy) {
        m_recordingStopRequested = true;
    }
}

void FfmpegDecoder::run() {
    if (m_stopRequest.load()) return;

    static const int newworkResult = avformat_network_init();
    if (newworkResult < 0) {
        emit errorOcc(ffmpegErr("Network init", newworkResult));
        return;
    }

    // Recorder Obj 추가
    StreamRecoder recorder;
    connect(&recorder, &StreamRecoder::recordingStarted, this, &FfmpegDecoder::recordingStarted, Qt::DirectConnection);
    connect(
        &recorder, &StreamRecoder::recordingFinished, this,
        [this](const QString& path, bool saved, const QString error) {
            {
                QMutexLocker locker(&m_frameMutex);
                m_recordingBusy = false;
            }
            emit recordingFinished(path, saved, error);
        },
        Qt::DirectConnection);

    // 입력 연결과 스트림 정보 관리
    AVFormatContext* format = nullptr;
    // 현재 연결의 디코딩 상태 관리
    AVCodecContext* codec = nullptr;
    // 디코더에 입력할 압축 데이터
    AVPacket* packet = nullptr;
    // 디코딩이 끝난 영상 데이터
    AVFrame* frame = nullptr;
    // 픽셀 형식 변환 관리
    SwsContext* convert = nullptr;

    const QString err = [&]() -> QString {
        format = avformat_alloc_context();
        if (!format) return QStringLiteral("Cannot allocate format context");
        format->interrupt_callback.callback = interruptCall;
        format->interrupt_callback.opaque = this;

        // FFmpeg에 전달할 Option
        AVDictionary* options = nullptr;

        av_dict_set(&options, "rtsp_transport", "tcp", 0);
        av_dict_set(&options, "allowed_media_types", "video", 0);
        av_dict_set(&options, "fflags", "nobuffer", 0);
        av_dict_set(&options, "timeout", "3000000", 0);

        const QByteArray addr = m_url.toEncoded(QUrl::FullyEncoded);
        setDeadline(5000);

        int result = avformat_open_input(&format, addr.constData(), nullptr, &options);
        av_dict_free(&options);
        if (result < 0) return ffmpegErr("Open RTSP", result);
        setDeadline(5000);

        // 코덱 종류, 영상 크기, 픽셀 형식, 스트림 구성 확인
        result = avformat_find_stream_info(format, nullptr);
        if (result < 0) return ffmpegErr("Find stream information", result);

        // 디코더 구현에 대한 정보
        const AVCodec* decoder = nullptr;
        const int videoStream = av_find_best_stream(format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
        if (videoStream < 0) return ffmpegErr("Find video stream", videoStream);

        // 현재 세션에서 사용하는 디코딩 상태
        codec = avcodec_alloc_context3(decoder);
        if (!codec) return QStringLiteral("Cannot allocate codec context");

        result = avcodec_parameters_to_context(codec, format->streams[videoStream]->codecpar);
        if (result < 0) return ffmpegErr("Copy codec parameters", result);

        codec->thread_count = 1;
        result = avcodec_open2(codec, decoder, nullptr);
        if (result < 0) {
            return ffmpegErr("Open video decoder", result);
        }

        packet = av_packet_alloc();
        frame = av_frame_alloc();

        if (!packet || !frame) return QStringLiteral("Cannot allocate packet or frame");

        // 디코더가 내보낼 수 있는 프레임을 받음
        const auto revFramse = [&]() -> int {
            while (!m_stopRequest.load()) {
                int revResult = avcodec_receive_frame(codec, frame);
                if (revResult == AVERROR(EAGAIN) || revResult == AVERROR_EOF) {
                    return 0;
                }
                if (revResult < 0) return revResult;

                if (frame->width <= 0 || frame->height <= 0 || frame->format < 0) {
                    av_frame_unref(frame);
                    return AVERROR_INVALIDDATA;
                }

                QImage img(frame->width, frame->height, QImage::Format_RGB888);
                if (img.isNull()) {
                    av_frame_unref(frame);
                    return AVERROR(ENOMEM);
                }

                // 입력 픽셀 형식과 밝기 범위 확인
                AVPixelFormat srcFormat = static_cast<AVPixelFormat>(frame->format);

                bool legacyFullRange = false;

                switch (srcFormat) {
                    case AV_PIX_FMT_YUVJ420P:
                        srcFormat = AV_PIX_FMT_YUV420P;
                        legacyFullRange = true;
                        break;
                    case AV_PIX_FMT_YUVJ422P:
                        srcFormat = AV_PIX_FMT_YUV422P;
                        legacyFullRange = true;
                        break;
                    case AV_PIX_FMT_YUVJ444P:
                        srcFormat = AV_PIX_FMT_YUV444P;
                        legacyFullRange = true;
                        break;
                    case AV_PIX_FMT_YUVJ440P:
                        srcFormat = AV_PIX_FMT_YUV440P;
                        legacyFullRange = true;
                        break;
                    case AV_PIX_FMT_YUVJ411P:
                        srcFormat = AV_PIX_FMT_YUV411P;
                        legacyFullRange = true;
                        break;
                    default:
                        break;
                }

                AVColorRange range = frame->color_range;

                if (range == AVCOL_RANGE_UNSPECIFIED) range = codec->color_range;

                const int srcFullRange = range == AVCOL_RANGE_JPEG ? 1 : range == AVCOL_RANGE_MPEG ? 0 : legacyFullRange ? 1 : 0;

                // 색상 변환 행렬 선택
                AVColorSpace colorspace = frame->colorspace;

                if (colorspace == AVCOL_SPC_UNSPECIFIED) colorspace = codec->colorspace;

                int matrix = SWS_CS_DEFAULT;

                switch (colorspace) {
                    case AVCOL_SPC_BT709:
                        matrix = SWS_CS_ITU709;
                        break;
                    case AVCOL_SPC_BT470BG:
                    case AVCOL_SPC_SMPTE170M:
                        matrix = SWS_CS_ITU601;
                        break;
                    case AVCOL_SPC_SMPTE240M:
                        matrix = SWS_CS_SMPTE240M;
                        break;
                    case AVCOL_SPC_BT2020_NCL:
                        matrix = SWS_CS_BT2020;
                        break;
                    default:
                        break;
                }
                // 입력, 출력 영상 크기 및 필셀 형식을 설정한 객체
                // 변환 컨텍스트 생성 또는 재사용
                convert = sws_getCachedContext(convert, frame->width, frame->height, srcFormat, frame->width, frame->height,
                                               AV_PIX_FMT_RGB24, SWS_BICUBIC, nullptr, nullptr, nullptr);

                if (!convert) {
                    av_frame_unref(frame);
                    return AVERROR(ENOMEM);
                }

                // YUV 입력 범위와 RGB 출력 범위 지정
                const int* coefficients = sws_getCoefficients(matrix);

                const int colorResult =
                    sws_setColorspaceDetails(convert, coefficients, srcFullRange, coefficients, 1, 0, 1 << 16, 1 << 16);

                if (colorResult < 0) {
                    av_frame_unref(frame);
                    return colorResult;
                }

                uint8_t* dest[4] = {img.bits(), nullptr, nullptr, nullptr};
                // 한해의 바이트 간격
                int destStride[4] = {static_cast<int>(img.bytesPerLine()), 0, 0, 0};
                // 실제 각 row에 pixel Data를 채움
                const int row = sws_scale(convert, frame->data, frame->linesize, 0, frame->height, dest, destStride);

                av_frame_unref(frame);

                if (row < 0) return AVERROR_INVALIDDATA;
                {
                    QMutexLocker locker(&m_frameMutex);
                    m_lastFrame = std::move(img);
                }
            }
            return 0;
        };

        {
            QMutexLocker locker(&m_recordingMutex);
            m_recordingAvailable = true;
        }

        while (!m_stopRequest.load()) {
            // 녹화 요청 가져오기
            QString startPath;
            bool stopRecording = false;
            {
                QMutexLocker locker(&m_recordingMutex);
                // 보관된 시작 경로를 가져오고 요청 변수 삭제
                startPath.swap(m_recordingStartPath);
                stopRecording = m_recordingStopRequested;
                m_recordingStopRequested = false;
            }
            // 녹화 시작 요청 처리
            if (!startPath.isEmpty()) {
                if (!stopRecording) {
                    // 시작 요청 처리 전 정지 요청도 도착한 경우
                    {
                        QMutexLocker locker(&m_recordingMutex);
                        m_recordingBusy = false;
                    }
                    emit recordingFinished(startPath, false, QString());
                } else {
                    QString recordingError;
                    const bool success = recorder.begin(startPath, format->streams[videoStream]->codecpar,
                                                        format->streams[videoStream]->time_base, &recordingError);
                    if (!success) {
                        {
                            QMutexLocker locker(&m_recordingMutex);
                            m_recordingBusy = false;
                        }
                        emit recordingFinished(startPath, false, recordingError);
                    }
                }
            }
            if (stopRecording) recorder.finish();

            setDeadline(3000);
            result = av_read_frame(format, packet);
            if (result == AVERROR(EAGAIN)) {
                QThread::msleep(2);
                continue;
            }
            if (result < 0) return ffmpegErr("Read RTSP packet", result);
            if (packet->stream_index != videoStream) {
                av_packet_unref(packet);
                continue;
            }
            // 녹화 패킷 전달 (녹화 중이 아니면 enqueue()=false 반환 후 아무것도 저장 안함
            recorder.enqueue(packet);

            result = avcodec_send_packet(codec, packet);
            // 디코더 출력이 남아 있다면 먼저 꺼낸 후 재입력
            while (result == AVERROR(EAGAIN) && !m_stopRequest.load()) {
                const int revResult = revFramse();
                if (revResult < 0) {
                    return ffmpegErr("Rev decoded frame", revResult);
                }
                // 화면 표시용 처리
                result = avcodec_send_packet(codec, packet);
            }
            av_packet_unref(packet);
            if (result < 0) return ffmpegErr("Send packet to decoder", result);
            result = revFramse();
            if (result < 0) return ffmpegErr("Decode or convert frame", result);
        }
        return {};
    }();
    // 녹화 요청 접수 중단
    QString cancelledPath;
    {
        QMutexLocker locker(&m_recordingMutex);
        m_recordingAvailable = false;
        cancelledPath.swap(m_recordingStartPath);
        m_recordingStopRequested = false;
    }
    // 접수된 녹화 패킷 처리 후 파일 마무리
    recorder.finish();
    recorder.wait();
    {
        QMutexLocker locker(&m_recordingMutex);
        m_recordingBusy = false;
    }
    if (!cancelledPath.isEmpty()) {
        emit recordingFinished(cancelledPath, false, QString());
    }

    sws_freeContext(convert);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    avformat_close_input(&format);

    // 사용자가 정지한 경우에는 오류 메시지를 출력하지 않음
    if (!m_stopRequest.load() && !err.isEmpty()) emit errorOcc(err);
}

qint64 FfmpegDecoder::nowMs() {
    using namespace std::chrono;

    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

int FfmpegDecoder::interruptCall(void* opaque) {
    auto* self = static_cast<FfmpegDecoder*>(opaque);

    if (self->m_stopRequest.load()) return 1;
    const qint64 deadline = self->m_deadlineMS.load();

    if (deadline > 0 && nowMs() >= deadline) return 1;

    return 0;
}

void FfmpegDecoder::setDeadline(int millisecond) {
    m_deadlineMS.store(nowMs() + millisecond);
}
