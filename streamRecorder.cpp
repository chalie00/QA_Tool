#include "streamRecorder.h"

#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>

#include <cerrno>

extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/error.h>
}

namespace {
QString ffmpegError(const QString& operation, int code) {
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(code, buffer, sizeof(buffer));
    return operation + ":" + QString::fromUtf8(buffer);
}
}  // End of Namespace

StreamRecoder::StreamRecoder(QObject* parent) : QThread(parent) {};
StreamRecoder::~StreamRecoder() {
    finish();
    wait();

    avcodec_parameters_free(&m_parameters);
}
bool StreamRecoder::begin(const QString& path, const AVCodecParameters* parameters, AVRational inputTimeBase, QString* error) {
    if (error) error->clear();
    const auto fail = [error](const QString& message) {
        if (error) *error = message;
        return false;
    };

    if (isRunning()) return fail("A recording session is already running");
    wait();

    if (!parameters || parameters->codec_type != AVMEDIA_TYPE_VIDEO) return fail("Video codec information is unavailable");
    if (inputTimeBase.num <= 0 || inputTimeBase.den <= 0) return fail("The video time base is invalid.");
    if (path.isEmpty()) return fail("The path is empty.");
    if (QFileInfo::exists(path)) return fail("The recording file already exists");

    avcodec_parameters_free(&m_parameters);
    m_parameters = avcodec_parameters_alloc();

    if (!m_parameters) return fail("Cannot allocate recording codec parameters.");

    const int result = avcodec_parameters_copy(m_parameters, parameters);

    if (result < 0) {
        avcodec_parameters_free(&m_parameters);
        return fail(ffmpegError("Copy codec parameters", result));
    }
    {
        QMutexLocker locker(&m_mutex);
        cleanQueueLocked();

        m_path = path;
        m_inputTimeBase = inputTimeBase;
        m_queueError.clear();
        m_accepting = true;
        m_stopping = false;
    }
    start();
    return true;
}
bool StreamRecoder::enqueue(const AVPacket* packet) {
    if (!packet) return false;

    QMutexLocker locker(&m_mutex);
    if (!m_accepting) return false;

    const bool queueFull = packet->size < 0 || m_queue.size() >= MaxQueuePackets || m_queueBytes + packet->size > MaxQueueBytes;

    if (queueFull) {
        m_queueError = "The recording queue is full.";
        m_accepting = false;
        m_stopping = true;
        m_available.wakeAll();
        return false;
    }

    AVPacket* copy = av_packet_clone(packet);
    if (!copy) {
        m_queueError = "Cannot allocate a recording packet.";
        m_accepting = false;
        m_stopping = true;
        m_available.wakeAll();
        return false;
    }
    m_queue.push_back(copy);
    m_queueBytes += copy->size;
    m_available.wakeOne();

    return true;
}

void StreamRecoder::finish() {
    QMutexLocker locker(&m_mutex);

    m_accepting = false;
    m_stopping = true;
    m_available.wakeAll();
}

void StreamRecoder::run() {
    AVFormatContext* output = nullptr;
    AVStream* outputStream = nullptr;

    bool headerWritten = false;
    bool wrotePackets = false;
    bool fileOpened = false;

    int64_t baseTimestamp = AV_NOPTS_VALUE;
    QString error;

    // 첫 기록 패킷을 받은 시점에 출력 파일을 만듦
    const auto openOutput = [&]() -> int {
        const QByteArray fileName = m_path.toUtf8();

        // 출력 파일을 관리할 객체 생성
        int result = avformat_alloc_output_context2(&output, nullptr, "matroska", fileName.constData());
        if (result < 0) return result;
        if (!output) return AVERROR(ENOMEM);

        // 새로운 트랙 추가(영상은 영상, 음석, 자막 트랙을 가질 수 있다)
        outputStream = avformat_new_stream(output, nullptr);
        if (!outputStream) return AVERROR(ENOMEM);

        // 입력 영상의 코덱 정보 복사
        result = avcodec_parameters_copy(outputStream->codecpar, m_parameters);
        if (result < 0) return result;

        outputStream->codecpar->codec_tag = 0;
        outputStream->time_base = m_inputTimeBase;

        // 실제 파일을 쓰기 모드로 열기
        result = avio_open(&output->pb, fileName.constData(), AVIO_FLAG_WRITE);
        if (result < 0) return result;
        fileOpened = true;

        // 파일 형식의 시작 정보 기록
        result = avformat_write_header(output, nullptr);
        if (result >= 0) headerWritten = true;

        return result;
    };

    while (true) {
        AVPacket* packet = nullptr;
        {
            QMutexLocker locker(&m_mutex);

            while (m_queue.empty() && !m_stopping) {
                m_available.wait(&m_mutex);
            }

            if (m_queue.empty() && m_stopping) break;

            packet = m_queue.front();
            m_queue.pop_front();
            m_queueBytes -= packet->size;
        }

        // 1. 첫 키프레임 전까지는 버림
        if (!headerWritten && !(packet->flags & AV_PKT_FLAG_KEY)) {
            av_packet_free(&packet);
            continue;
        }

        // 2. 이 예제에서는 유효한 PTS(프레임을 화면에 표시한 시각)/DTS(프레임을 디코딩할 시각) 를 요구
        if (packet->pts == AV_NOPTS_VALUE || packet->dts == AV_NOPTS_VALUE) {
            error = "The video packet has no valid PTS/DTS.";
            av_packet_free(&packet);
            break;
        }

        // 3. 첫 키프레임에서 파일을 준비합니다.
        if (!headerWritten) {
            baseTimestamp = packet->dts;
            const int result = openOutput();
            if (result < 0) {
                error = ffmpegError("Open recording file", result);
                av_packet_free(&packet);
                break;
            }
        }

        // 4. PTS/DTS에서 같은 기준값을 뺀다
        packet->pts -= baseTimestamp;
        packet->dts -= baseTimestamp;

        // write_header()가 출력 time_base를 변경할 수 있으므로 현재 outputStream->time_base를 사용
        av_packet_rescale_ts(packet, m_inputTimeBase, outputStream->time_base);

        packet->stream_index = outputStream->index;
        packet->pos = -1;

        // 5. 압축된 영상 패킷을 저장 (압축 패킷을 전달하여 출력 컨테이너에 저장
        const int result = av_interleaved_write_frame(output, packet);
        av_packet_free(&packet);

        if (result < 0) {
            error = ffmpegError("Write recording packet", result);
            break;
        }

        if (!wrotePackets) {
            wrotePackets = true;
            emit recordingStarted(m_path);
        }
    }

    // 이후에는 새 패킷을 받지 않음
    {
        QMutexLocker locker(&m_mutex);
        m_accepting = false;
        m_stopping = true;
        if (error.isEmpty()) error = m_queueError;
        cleanQueueLocked();
    }

    if (headerWritten) {
        const int result = av_write_trailer(output);
        if (result < 0 && error.isEmpty()) error = ffmpegError("Finalize recording file", result);
    }

    if (output && output->pb) {
        const int result = avio_closep(&output->pb);
        if (result < 0 && error.isEmpty()) error = ffmpegError("Close recording file", result);
    }
    avformat_free_context(output);

    // 한 패킷도 저장하지 못한 파일은 남기지 않음
    if (fileOpened && !wrotePackets) QFile::remove(m_path);

    emit recordingFinished(m_path, wrotePackets && error.isEmpty(), error);
}

void StreamRecoder::cleanQueueLocked() {
    for (AVPacket* packet : m_queue) {
        av_packet_free(&packet);
    }
    m_queue.clear();
    m_queueBytes = 0;
}
