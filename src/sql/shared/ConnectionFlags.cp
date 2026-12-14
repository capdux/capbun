pub @packed struct ConnectionFlags {
    is_ready_for_query: bool = false,
    is_processing_data: bool = false,
    use_unnamed_prepared_statements: bool = false,
    waiting_to_prepare: bool = false,
    has_backpressure: bool = false,
    used_sasl: bool = false,
    used_channel_binding: bool = false,
    is_writing: bool = false,
}
