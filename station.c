#include "common.h"

static void log_station(FILE *log_file, int station_id, const char *message) {
    char prefix[32];
    snprintf(prefix, sizeof(prefix), "Station %d: ", station_id);
    log_event(log_file, prefix, message);
}

static bool parse_frame_line(const char *line, FrameSpec *frame) {
    return sscanf(line, "Frame %d, To Station %d", &frame->frame_id, &frame->dest_station) == 2;
}

static int random_backoff_slots(int collision_count) {
    int exponent;
    int upper_bound;

    if (collision_count <= 0) {
        return 0;
    }

    exponent = collision_count <= 10 ? collision_count : 10;
    upper_bound = (1 << exponent) - 1;
    return rand() % (upper_bound + 1);
}

static bool handle_async_messages(socket_handle_t sockfd, FILE *log_file, int station_id, int timeout_ms,
                                  bool *collision_seen) {
    int ready = wait_for_socket(sockfd, timeout_ms);
    if (ready < 0) {
        if (socket_error_interrupted()) {
            return false;
        }
        fatal_socket("select");
    }

    if (ready == 0) {
        return false;
    }

    while (ready > 0) {
        BusMessage msg;
        struct sockaddr_in sender_addr;
        char line[256];
        int received = recv_message(sockfd, &msg, &sender_addr);
        if (received < 0) {
            if (socket_error_would_block()) {
                break;
            }
            fatal_socket("recvfrom");
        }

        if (msg.msg_type == MSG_COLLISION) {
            *collision_seen = true;
            snprintf(line, sizeof(line), "Collision notice received for frame transmission");
            log_station(log_file, station_id, line);
        } else if (msg.msg_type == MSG_DELIVER) {
            snprintf(line, sizeof(line), "Receive part %d of frame %d from Station %d",
                     msg.part_no, msg.frame_id, msg.source_station);
            log_station(log_file, station_id, line);
        } else if (msg.msg_type == MSG_REGISTER_ACK) {
            log_station(log_file, station_id, "Registration acknowledged by CBP");
        }

        ready = wait_for_socket(sockfd, 0);
        if (ready < 0) {
            break;
        }
    }

    return true;
}

static void perform_backoff(FILE *log_file, int station_id, int slots) {
    char line[256];
    snprintf(line, sizeof(line), "A collision informed, wait for %d time slot%s",
             slots, slots == 1 ? "" : "s");
    log_station(log_file, station_id, line);
    millisleep(slots * SLOT_TIME_MS);
}

static void align_to_shared_start_window(FILE *log_file, int station_id) {
    long long now_ms = current_time_millis();
    int wait_ms;
    char line[256];

    wait_ms = START_ALIGN_WINDOW_MS - (int)(now_ms % START_ALIGN_WINDOW_MS);
    if (wait_ms == START_ALIGN_WINDOW_MS) {
        wait_ms = 0;
    }

    if (wait_ms > 0) {
        snprintf(line, sizeof(line), "Synchronize start by waiting %d ms", wait_ms);
        log_station(log_file, station_id, line);
        millisleep(wait_ms);
    }
}

static void wait_for_idle_bus(socket_handle_t sockfd, const struct sockaddr_in *bus_addr, FILE *log_file,
                              int station_id) {
    while (1) {
        BusMessage request;
        int ready;
        char line[256];

        memset(&request, 0, sizeof(request));
        request.msg_type = MSG_SENSE;
        request.station_id = station_id;
        send_message(sockfd, bus_addr, &request);

        ready = wait_for_socket(sockfd, SLOT_TIME_MS);
        if (ready > 0) {
            BusMessage reply;
            struct sockaddr_in sender_addr;
            if (recv_message(sockfd, &reply, &sender_addr) >= 0) {
                if (reply.msg_type == MSG_SENSE_REPLY && reply.bus_busy == 0) {
                    millisleep(POST_SENSE_TX_DELAY_MS);
                    return;
                }

                if (reply.msg_type == MSG_SENSE_REPLY && reply.bus_busy != 0) {
                    snprintf(line, sizeof(line), "Bus busy, wait for 1 time slot before sensing again");
                    log_station(log_file, station_id, line);
                    millisleep(SLOT_TIME_MS);
                    continue;
                }

                if (reply.msg_type == MSG_DELIVER) {
                    snprintf(line, sizeof(line), "Receive part %d of frame %d from Station %d",
                             reply.part_no, reply.frame_id, reply.source_station);
                    log_station(log_file, station_id, line);
                }
            }
        } else {
            snprintf(line, sizeof(line), "No carrier-sense reply, wait for 1 time slot before retry");
            log_station(log_file, station_id, line);
            millisleep(SLOT_TIME_MS);
        }
    }
}

static bool send_frame(socket_handle_t sockfd, const struct sockaddr_in *bus_addr, FILE *log_file,
                       int station_id, const FrameSpec *frame) {
    int collisions = 0;

    while (collisions < MAX_COLLISIONS) {
        BusMessage msg;
        bool collision_seen = false;
        char line[256];

        memset(&msg, 0, sizeof(msg));
        msg.msg_type = MSG_FRAME_PART;
        msg.station_id = station_id;
        msg.source_station = station_id;
        msg.dest_station = frame->dest_station;
        msg.frame_id = frame->frame_id;

        wait_for_idle_bus(sockfd, bus_addr, log_file, station_id);

        msg.part_no = 1;
        snprintf(msg.payload, sizeof(msg.payload), "frame-%d-part-1", frame->frame_id);
        send_message(sockfd, bus_addr, &msg);
        snprintf(line, sizeof(line), "Send part 1 of frame %d to Station %d",
                 frame->frame_id, frame->dest_station);
        log_station(log_file, station_id, line);

        handle_async_messages(sockfd, log_file, station_id, PART_GAP_MS, &collision_seen);
        if (collision_seen) {
            collisions++;
            perform_backoff(log_file, station_id, random_backoff_slots(collisions));
            continue;
        }

        msg.part_no = 2;
        snprintf(msg.payload, sizeof(msg.payload), "frame-%d-part-2", frame->frame_id);
        send_message(sockfd, bus_addr, &msg);
        snprintf(line, sizeof(line), "Send part 2 of frame %d to Station %d",
                 frame->frame_id, frame->dest_station);
        log_station(log_file, station_id, line);

        handle_async_messages(sockfd, log_file, station_id, SLOT_TIME_MS, &collision_seen);
        if (collision_seen) {
            collisions++;
            perform_backoff(log_file, station_id, random_backoff_slots(collisions));
            continue;
        }

        snprintf(line, sizeof(line), "Frame %d delivered successfully to Station %d",
                 frame->frame_id, frame->dest_station);
        log_station(log_file, station_id, line);
        return true;
    }

    {
        char line[256];
        snprintf(line, sizeof(line),
                 "Frame %d failed after 16 collisions and retransmissions suspended",
                 frame->frame_id);
        log_station(log_file, station_id, line);
    }
    return false;
}

static void drain_incoming_messages(socket_handle_t sockfd, FILE *log_file, int station_id) {
    int quiet_time = 0;

    while (quiet_time < QUIET_EXIT_TOTAL_MS) {
        bool collision_seen = false;
        if (handle_async_messages(sockfd, log_file, station_id, QUIET_EXIT_POLL_MS, &collision_seen)) {
            quiet_time = 0;
        } else {
            quiet_time += QUIET_EXIT_POLL_MS;
        }
    }
}

int main(int argc, char *argv[]) {
    int station_id;
    int local_port;
    int bus_port;
    socket_handle_t sockfd;
    FILE *input_file;
    FILE *log_file;
    char line[MAX_LINE_LEN];
    struct sockaddr_in local_addr;
    struct sockaddr_in bus_addr;
    BusMessage register_msg;
    int optval = 1;

    if (argc != 7) {
        fprintf(stderr,
                "Usage: %s <station_id> <local_port> <bus_ip> <bus_port> <input_file> <log_file>\n",
                argv[0]);
        return EXIT_FAILURE;
    }

    station_id = atoi(argv[1]);
    local_port = atoi(argv[2]);
    bus_port = atoi(argv[4]);

    srand((unsigned int)(time(NULL) ^ (station_id << 8)));

    input_file = fopen(argv[5], "r");
    if (input_file == NULL) {
        fatal("fopen input");
    }

    log_file = fopen(argv[6], "w");
    if (log_file == NULL) {
        fatal("fopen log");
    }

    network_init();

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_is_invalid(sockfd)) {
        fatal_socket("socket");
    }

#ifdef _WIN32
    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, (const char *)&optval, sizeof(optval));
#else
    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));
#endif

    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_addr.s_addr = INADDR_ANY;
    local_addr.sin_port = htons((uint16_t)local_port);

    if (bind(sockfd, (struct sockaddr *)&local_addr, sizeof(local_addr)) < 0) {
        fatal("bind");
    }

    memset(&bus_addr, 0, sizeof(bus_addr));
    bus_addr.sin_family = AF_INET;
    bus_addr.sin_port = htons((uint16_t)bus_port);
    if (inet_pton(AF_INET, argv[3], &bus_addr.sin_addr) <= 0) {
        fatal("inet_pton");
    }

    memset(&register_msg, 0, sizeof(register_msg));
    register_msg.msg_type = MSG_REGISTER;
    register_msg.station_id = station_id;
    register_msg.listen_port = local_port;
    send_message(sockfd, &bus_addr, &register_msg);

    {
        bool collision_seen = false;
        handle_async_messages(sockfd, log_file, station_id, 200, &collision_seen);
    }

    millisleep(STARTUP_SYNC_MS);
    align_to_shared_start_window(log_file, station_id);

    while (fgets(line, sizeof(line), input_file) != NULL) {
        FrameSpec frame;
        if (!parse_frame_line(line, &frame)) {
            continue;
        }
        send_frame(sockfd, &bus_addr, log_file, station_id, &frame);
        {
            bool collision_seen = false;
            handle_async_messages(sockfd, log_file, station_id, 10, &collision_seen);
        }
    }

    log_station(log_file, station_id, "No more frames to send");
    drain_incoming_messages(sockfd, log_file, station_id);
    log_station(log_file, station_id, "Station shutting down after idle wait");

    fclose(input_file);
    fclose(log_file);
    close_socket(sockfd);
    network_cleanup();
    return EXIT_SUCCESS;
}
