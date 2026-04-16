#include "common.h"

typedef enum {
    BUS_IDLE = 0,
    BUS_WAIT_SECOND = 1,
    BUS_READY_TO_SEND = 2,
    BUS_AFTER_PART1 = 3
} BusState;

typedef struct {
    bool active;
    int station_id;
    struct sockaddr_in addr;
} StationInfo;

typedef struct {
    bool active;
    int frame_id;
    int source_station;
    int dest_station;
    struct sockaddr_in source_addr;
} BufferedFrame;

static StationInfo stations[MAX_STATIONS + 1];

static void log_bus(FILE *log_file, const char *message) {
    log_event(log_file, "CBP: ", message);
}

static void register_station(const BusMessage *msg, const struct sockaddr_in *addr, FILE *log_file) {
    char line[256];

    if (msg->station_id < 1 || msg->station_id > MAX_STATIONS) {
        return;
    }

    stations[msg->station_id].active = true;
    stations[msg->station_id].station_id = msg->station_id;
    stations[msg->station_id].addr = *addr;

    snprintf(line, sizeof(line), "Registered Station %d at UDP port %d", msg->station_id, ntohs(addr->sin_port));
    log_bus(log_file, line);
}

static void send_collision_notice(socket_handle_t sockfd, int station_a, int station_b, FILE *log_file) {
    BusMessage msg;
    char line[256];

    memset(&msg, 0, sizeof(msg));
    msg.msg_type = MSG_COLLISION;

    if (station_a >= 1 && station_a <= MAX_STATIONS && stations[station_a].active) {
        msg.station_id = station_a;
        send_message(sockfd, &stations[station_a].addr, &msg);
    }

    if (station_b >= 1 && station_b <= MAX_STATIONS && station_b != station_a && stations[station_b].active) {
        msg.station_id = station_b;
        send_message(sockfd, &stations[station_b].addr, &msg);
    }

    snprintf(line, sizeof(line), "Inform Station %d, Station %d, a collision", station_a, station_b);
    log_bus(log_file, line);
}

static void log_received_part(FILE *log_file, const BusMessage *msg) {
    char line[256];
    snprintf(line, sizeof(line),
             "Receive part %d of frame %d from Station %d, to Station %d",
             msg->part_no, msg->frame_id, msg->source_station, msg->dest_station);
    log_bus(log_file, line);
}

static void deliver_part(socket_handle_t sockfd, const BufferedFrame *frame, int part_no, FILE *log_file) {
    BusMessage msg;
    char line[256];

    if (frame->dest_station < 1 || frame->dest_station > MAX_STATIONS || !stations[frame->dest_station].active) {
        snprintf(line, sizeof(line),
                 "Drop frame %d from Station %d because Station %d is not registered",
                 frame->frame_id, frame->source_station, frame->dest_station);
        log_bus(log_file, line);
        return;
    }

    memset(&msg, 0, sizeof(msg));
    msg.msg_type = MSG_DELIVER;
    msg.frame_id = frame->frame_id;
    msg.source_station = frame->source_station;
    msg.dest_station = frame->dest_station;
    msg.part_no = part_no;

    snprintf(msg.payload, sizeof(msg.payload), "frame-%d-part-%d", frame->frame_id, part_no);
    send_message(sockfd, &stations[frame->dest_station].addr, &msg);

    snprintf(line, sizeof(line),
             "Transfer part %d of frame %d from Station %d, to Station %d",
             part_no, frame->frame_id, frame->source_station, frame->dest_station);
    log_bus(log_file, line);
}

static bool handle_interrupting_part1(const BusMessage *msg, BufferedFrame *buffered_frame, BusState *state,
                                      socket_handle_t sockfd, FILE *log_file) {
    if (msg->msg_type != MSG_FRAME_PART || msg->part_no != 1) {
        return false;
    }

    log_received_part(log_file, msg);
    send_collision_notice(sockfd, buffered_frame->source_station, msg->source_station, log_file);
    buffered_frame->active = false;
    *state = BUS_IDLE;
    return true;
}

static void reply_carrier_sense(socket_handle_t sockfd, const BusMessage *request,
                                const struct sockaddr_in *sender_addr, BusState state) {
    BusMessage reply;

    memset(&reply, 0, sizeof(reply));
    reply.msg_type = MSG_SENSE_REPLY;
    reply.station_id = request->station_id;
    reply.bus_busy = (state != BUS_IDLE);

    send_message(sockfd, sender_addr, &reply);
}

int main(int argc, char *argv[]) {
    int port;
    socket_handle_t sockfd;
    FILE *log_file;
    struct sockaddr_in server_addr;
    BusState state = BUS_IDLE;
    BufferedFrame buffered_frame;

    if (argc != 3) {
        fprintf(stderr, "Usage: %s <listen_port> <log_file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    port = atoi(argv[1]);
    memset(&buffered_frame, 0, sizeof(buffered_frame));

    log_file = fopen(argv[2], "w");
    if (log_file == NULL) {
        fatal("fopen");
    }

    network_init();

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_is_invalid(sockfd)) {
        fatal_socket("socket");
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons((uint16_t)port);

    if (bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        fatal("bind");
    }

    log_bus(log_file, "Communication Bus Process started");

    while (1) {
        BusMessage msg;
        struct sockaddr_in sender_addr;
        int received = recv_message(sockfd, &msg, &sender_addr);
        if (received < 0) {
            if (socket_error_interrupted()) {
                continue;
            }
            fatal_socket("recvfrom");
        }

        if (msg.msg_type == MSG_REGISTER) {
            BusMessage ack;
            register_station(&msg, &sender_addr, log_file);
            memset(&ack, 0, sizeof(ack));
            ack.msg_type = MSG_REGISTER_ACK;
            ack.station_id = msg.station_id;
            send_message(sockfd, &sender_addr, &ack);
            continue;
        }

        if (msg.msg_type == MSG_SENSE) {
            reply_carrier_sense(sockfd, &msg, &sender_addr, state);
            continue;
        }

        if (msg.msg_type != MSG_FRAME_PART) {
            continue;
        }

        log_received_part(log_file, &msg);

        if (state == BUS_IDLE) {
            if (msg.part_no == 1) {
                buffered_frame.active = true;
                buffered_frame.frame_id = msg.frame_id;
                buffered_frame.source_station = msg.source_station;
                buffered_frame.dest_station = msg.dest_station;
                buffered_frame.source_addr = sender_addr;
                state = BUS_WAIT_SECOND;
            }
            continue;
        }

        if (state == BUS_WAIT_SECOND) {
            if (msg.part_no == 1 && msg.source_station != buffered_frame.source_station) {
                send_collision_notice(sockfd, buffered_frame.source_station, msg.source_station, log_file);
                buffered_frame.active = false;
                state = BUS_IDLE;
                continue;
            }

            if (msg.part_no == 2 &&
                msg.source_station == buffered_frame.source_station &&
                msg.frame_id == buffered_frame.frame_id) {
                state = BUS_READY_TO_SEND;

                if (wait_for_socket(sockfd, TRANSFER_GAP_MS) > 0) {
                    BusMessage interrupt_msg;
                    struct sockaddr_in interrupt_addr;
                    if (recv_message(sockfd, &interrupt_msg, &interrupt_addr) >= 0 &&
                        handle_interrupting_part1(&interrupt_msg, &buffered_frame, &state, sockfd, log_file)) {
                        continue;
                    }
                }

                if (state == BUS_READY_TO_SEND && buffered_frame.active) {
                    deliver_part(sockfd, &buffered_frame, 1, log_file);
                    state = BUS_AFTER_PART1;
                }

                if (state == BUS_AFTER_PART1 && wait_for_socket(sockfd, TRANSFER_GAP_MS) > 0) {
                    BusMessage interrupt_msg;
                    struct sockaddr_in interrupt_addr;
                    if (recv_message(sockfd, &interrupt_msg, &interrupt_addr) >= 0 &&
                        handle_interrupting_part1(&interrupt_msg, &buffered_frame, &state, sockfd, log_file)) {
                        continue;
                    }
                }

                if (state == BUS_AFTER_PART1 && buffered_frame.active) {
                    deliver_part(sockfd, &buffered_frame, 2, log_file);
                    buffered_frame.active = false;
                    state = BUS_IDLE;
                }
            }
        }
    }

    fclose(log_file);
    close_socket(sockfd);
    network_cleanup();
    return EXIT_SUCCESS;
}
